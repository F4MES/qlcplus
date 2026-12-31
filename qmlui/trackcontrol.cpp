/*
  Q Light Controller Plus
  trackcontrol.cpp

  TRACK_APP_CONTROL_R711: see trackcontrol.h. The mockup he approved is the drawing (r16/mock, busk.js): the times, the
  give-back, AGAIN's listening, WIND UP's ends, what a throw is, are its own.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <cmath>

#include "trackcontrol.h"
#include "trackengine.h"
#include "inputoutputmap.h"
#if __has_include("trackaim.h")
#include "trackaim.h"                    // TRACK_APP_AIM_R710: where a head's light lands
#include "trackbeam.h"                   // TRACK_APP_BEAM_R712: how wide it is there, and the zoom for it
#define CONTROL_AIMS 1
#else
#define CONTROL_AIMS 0                   // (a tree without it: the heads stay on the engine's aim and only light)
#endif
#include "functionparent.h"
#include "mastertimer.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "universe.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

/* ---- what can be turned ---- */
// the rest of the room while he plays (Tobias 12-25, r17/rest/BRIEF.md): lasers, bars, strobes and Minis go OUT - a beam at a
// quarter looks almost as strong as a full one. The heads are the room's base: they glow, steady, in the room's colour. Under a
// throw, around the lit ball and in the dark nothing glows
#define CONTROL_REST_HEADS  0.15         // ... about what they give by themselves on the average (measured: 4 to 26 %)
#define CONTROL_REST_LEAST  0.05         // ... in a groove or a break at 35 % ENERGY, where they give no more (a tap must not turn a
                                         // quiet room up): from here to the full glow at 85 %
#define CONTROL_REST_TOUCH  0.10         // ... at most this beside the ones that go to his finger
#define CONTROL_REST_WIND   0.25         // WIND UP's own light under a pad
#define CONTROL_PLAYS_ON    1.6          // taps no further apart than this many beats are one run: the room is not given back between them
#define CONTROL_HAND_MS     3000         // "still held": nobody has said so for this long - the finger is gone
#define CONTROL_FRAME_MS    10
#define CONTROL_MIRROR_MS   1500         // the bars' mirrors: where his own aim has sent them they are after this
#define CONTROL_FAR_MS      2000         // ... from under his limit, or from a place nobody knows: this long dark (as SOLO, r707Held)
#define CONTROL_UNDER       24           // ... his limit: this far under home from 60 % ENERGY, not at all below (ENGINE_AIM_REACH)
#define CONTROL_LATE        4.0          // WIND UP: beats it waits for a drop that comes late
#define CONTROL_TO_DROP     8.5          // TRACK_APP_LANDDROP_R726: beats, a drop this near is what DARK and NEXT LOOK land on
#define CONTROL_LONGEST     8.0          // beats without a 1 (a DJ loop inside the bar): then light back all the same
#define CONTROL_KEEP        8.0          // beats the animation laser's own picture stays up in the dark after a hit

#define CONTROL_HEADS       3            // the heads that go to the finger (two at least, where they reach)
#define CONTROL_REACH       (5.8 / TRACK_AIM_WIDE)           // ... that hang no further from it than this (metres)
#define CONTROL_PAN_SPEED   180.0        // degrees a second: no faster than the motors, so that CONTROL knows where they are
#define CONTROL_TILT_SPEED  110.0

#define CONTROL_WIND_LEAST  128.0        // WIND UP closes the heads from here at least: from a sharp beam there is nothing to see
#define CONTROL_BLACK_WIDE  196.0        // the heads' zoom under BLACKOUT, where the engine has none, when nobody knows what it was: in a break ...
#define CONTROL_BLACK_MID   112.0        // ... and in a beat (the engine's own steps, ensureZoomScenes)
#define CONTROL_RING        0.9          // beats a break's swell has at least, before the black takes it on the beat

#define CONTROL_INTENSITY   0            // Function::Intensity (as ENGINE_INTENSITY_ATTR)

namespace
{
const char *const kindNames[] = { "bars", "strobes", "heads", "laser", "minis" };

struct Place { int dmx; qreal x, y; };
// the lamps the engine's map has no place for (the mockup's: seen from the DJ, 0 left .. 1 right, 0 the DJ .. 1 the back wall)
const Place places[] = {
    { 300, 0.978, 0.133 }, { 319, 0.978, 0.236 }, { 338, 0.978, 0.421 }, { 376, 0.978, 0.641 },
    { 357, 0.435, 0.511 }, { 395, 0.430, 0.745 }, { 203, 0.010, 0.012 }, { 219, 0.910, 0.800 }
};
const qreal roomShape = 560.0 / 896.0;   // the drawing's width over its depth: his finger, and how the light runs over the map
const qreal barLong = 0.085;             // a laser bar is this long, of the depth

int kindOf(const QString &type)
{
    // TRACK_APP_CONTROL2_R713: a place in the room is a pad as a lamp type is
    static const char *const places2[] = { "back", "dj", "left", "right" };
    for (int k = 0; k < TrackControl::PlaceEnd - TrackControl::PlaceBack; k++)
        if (type == QLatin1String(places2[k]))
            return TrackControl::PlaceBack + k;
    for (int k = 0; k < TrackControl::Minis; k++)
        if (type == QLatin1String(kindNames[k]))
            return k;
    return -1;
}

int toAndFro(int n, int count)
{
    if (count <= 1)
        return 0;
    const int turn = 2 * count - 2;
    const int p = ((n % turn) + turn) % turn;
    return p < count ? p : turn - p;
}

// TRACK_APP_BARENDS_R722 (Tobias at the rig, 12-26: every bar began in the wrong end): eye 0 is the one towards the DJ. The two on the wine shelf hang
// turned: litScene() counts their channels backwards
qreal eyeY(qreal bar, int eye) { return bar + (eye - 3.5) / 8.0 * barLong; }

bool isDrop(const QString &state) { return state == QLatin1String("drop"); }

qreal swingLight(qreal degrees)
{
    // a head that turns: full on the spot, little in a long swing
    return degrees <= 12.0 ? 1.0 : degrees <= 45.0 ? 1.0 - 0.7 * (degrees - 12.0) / 33.0 : qMax(0.12, 0.30 - 0.18 * (degrees - 45.0) / 45.0);
}

qreal fallOf(bool longOne, qreal beats)
{
    // a hit's light: short, or a break's long swell that dies over a bar
    if (beats < 0.0 || beats > (longOne ? 5.0 : 1.3))
        return 0.0;
    return std::exp((longOne ? -0.8 : -2.7) * beats);
}
}

TrackControl::TrackControl(TrackEngine *engine)
    : e(engine)
{
    m_timer.setInterval(CONTROL_FRAME_MS);
    m_timer.setTimerType(Qt::PreciseTimer);
    QObject::connect(&m_timer, &QTimer::timeout, e, [this]() { frame(); });
    m_whiteGone.setSingleShot(true);         // TRACK_APP_WHITE_R718
    QObject::connect(&m_whiteGone, &QTimer::timeout, e, [this]() { whiteKey(3, m_whiteKey.hand, 0); });
}

TrackControl::~TrackControl()
{
    m_timer.stop();
}

/* =====================================================================
 *  The clock
 * ===================================================================== */

qint64 TrackControl::e_now() const { return e->m_clock.elapsed(); }

qreal TrackControl::within(qint64 now) const
{
    if (beatMs() <= 0.0)
        return 0.0;
    return qBound(0.0, qreal(now - m_startMs) / beatMs(), 0.999);
}

bool TrackControl::stalled(qint64 now) const
{
    return beatMs() <= 0.0 || now - m_startMs > qint64(2.0 * beatMs());
}

bool TrackControl::quiet() const
{
    return m_state == QLatin1String("break") || m_state == QLatin1String("intro") || m_state == QLatin1String("outro");
}

bool TrackControl::ready() const
{
    // a track plays under the engine's hand and the show is on (as SOLO asks it). (TRACK_APP_CONTROLSTART_R719: over the start scene too)
    return tracked() && unlocked();
}

QStringList TrackControl::types(bool tonight) const
{
    QStringList out = e->r707Types(tonight);
    if (tonight && e->aniControlOn() == false)
        out.removeAll(QStringLiteral("laser"));              // TRACK_APP_LASERSWITCH_R712: CONTROL is off for it (RIG)
    return out;
}

/* =====================================================================
 *  The lamps and their scenes
 * ===================================================================== */

bool TrackControl::lamps()
{
    QString key;
    for (const QString &group : std::as_const(e->m_groupOrder))
    {
        key += group + QLatin1Char(':');
        const QList<quint32> &fixtures = e->m_groups[group].fixtures;
        for (quint32 f : fixtures)
            key += QString::number(f) + QLatin1Char(',');
    }
    if (key == m_lampKey)
        return m_lamps.isEmpty() == false;
    letGo();
    m_turns.clear();
    m_zooms.clear();
    m_zoomsRead = false;
    m_lampKey = key;
    m_lamps.clear();
    m_litIds.clear();
    m_litFresh.clear();
    m_picture = Function::invalidId();
    for (const QString &group : std::as_const(e->m_groupOrder))
    {
        const TrackGroup &g = e->m_groups[group];
        const int kind = e->smallWash(group) ? int(Minis) : kindOf(e->r707TypeOf(group));
        if (kind < 0 || (kind == Minis && g.rgb == false))
            continue;
        for (quint32 f : g.fixtures)
        {
            Fixture *fxi = e->m_doc->fixture(f);
            if (fxi == nullptr || e->dimmerChannel(fxi) == QLCChannel::invalid())
                continue;
            Lamp lamp;
            lamp.fixture = f;
            lamp.group = group;
            lamp.kind = kind;
            lamp.dmx = int(fxi->address()) + 1;
            if (e->roomOf(f, &lamp.x, &lamp.y) == false)
                for (const Place &p : places)
                    if (p.dmx == lamp.dmx && fxi->universe() == 0)
                    {
                        lamp.x = p.x;
                        lamp.y = p.y;
                    }
            lamp.shelf = kind == Bars && lamp.x < 0.6;
            lamp.rowX = lamp.x;
            lamp.rowY = lamp.y;
            if (kind == Heads)
                e->hangsOf(f, &lamp.x, &lamp.y);     // TRACK_APP_TRUEROOM_R720
            m_lamps.append(lamp);
        }
    }
    // the walks: the strobes along his chase, from the back on the right to the DJ on the left; the bars from the DJ to the back
    for (int kind = 0; kind < Kinds; kind++)
    {
        QVector<int> order;
        for (int i = 0; i < m_lamps.count(); i++)
            if (m_lamps.at(i).kind == kind)
                order << i;
        if (kind == Bars || kind == Strobes)
            std::stable_sort(order.begin(), order.end(), [this, kind](int a, int b) {
                const Lamp &p = m_lamps.at(a), &q = m_lamps.at(b);
                return kind == Bars ? p.y < q.y : p.x + p.y > q.x + q.y;
            });
        for (int i = 0; i < order.count(); i++)
            m_lamps[order.at(i)].place = i;
    }
    homes();
    rig2();                                  // TRACK_APP_CONTROL2_R713
    rig3();                                  // TRACK_APP_HANDS_R714
    return m_lamps.isEmpty() == false;
}

void TrackControl::homes()
{
    // where a bar's mirror stands at home: the aim he calls UP. The show's own - homePosition() answers with the aim his hand
    // holds them on, and that may be DOWN
    QHash<QString, quint32> ups;
    for (Lamp &lamp : m_lamps)
    {
        if (lamp.kind != Bars)
            continue;
        lamp.tilt = QLCChannel::invalid();
        lamp.home = -1;
        const Fixture *fxi = e->m_doc->fixture(lamp.fixture);
        for (quint32 ch = 0; fxi != nullptr && ch < fxi->channels() && lamp.tilt == QLCChannel::invalid(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch != nullptr && qch->group() == QLCChannel::Tilt && qch->controlByte() == QLCChannel::MSB)
                lamp.tilt = ch;
        }
        if (ups.contains(lamp.group) == false)
            ups.insert(lamp.group, e->findHomePosition(lamp.group));
        const Scene *up = qobject_cast<const Scene *>(e->m_doc->function(ups.value(lamp.group)));
        const QList<SceneValue> values = up != nullptr ? up->values() : QList<SceneValue>();
        for (const SceneValue &sv : values)
            if (sv.fxi == lamp.fixture && sv.channel == lamp.tilt)
                lamp.home = int(sv.value);
    }
}

Scene *TrackControl::made(quint32 id, const QString &name, bool *fresh) const
{
    Scene *scene = qobject_cast<Scene *>(e->m_doc->function(id));
    if (scene != nullptr && scene->name() == name && scene->values().isEmpty() == false)
    {
        if (fresh != nullptr)
            *fresh = false;
        return scene;
    }
    if (fresh != nullptr)
        *fresh = true;
    return e->r497BloomScene(id, name);      // (found by its name or made, empty)
}

void TrackControl::prepare()
{
    // each lamp's two dimmer scenes: what the engine's picture is turned down with, and what CONTROL's own light stands on
    homes();
    for (Lamp &lamp : m_lamps)
    {
        Fixture *fxi = e->m_doc->fixture(lamp.fixture);
        if (fxi == nullptr)
            continue;
        const SceneValue full(lamp.fixture, e->dimmerChannel(fxi), 255);
        const QString name = QStringLiteral("TRACK R711: control rest %1").arg(lamp.dmx);
        bool fresh = false;
        Scene *rest = made(lamp.rest, name, &fresh);
        if (rest != nullptr && fresh)
        {
            rest->setValue(full);
            rest->setBlendMode(Universe::FilterBlend);
        }
        lamp.rest = rest != nullptr ? rest->id() : Function::invalidId();
        Scene *level = made(lamp.level, QStringLiteral("TRACK R711: control level %1").arg(lamp.dmx), &fresh);
        if (level != nullptr && fresh)
        {
            level->setValue(full);
            level->setBlendMode(Universe::ReplaceBlend);
        }
        lamp.level = level != nullptr ? level->id() : Function::invalidId();
    }
    zoomsMade();
    prepare2();                              // TRACK_APP_CONTROL2_R713
    prepare3();                              // TRACK_APP_HANDS_R714
}

quint32 TrackControl::litScene(const Lamp &lamp, const QString &colour, int eyes)
{
    // the lamp in this colour: the group's own colour scene's values for it - never its aim, zoom or speed, not its
    // dimmer - every other colour nought, the shutter open, no strobe, no programme of the lamp's own (r498RushMasks)
    if (colour.startsWith(QLatin1Char('#')))
        return colour.startsWith(QLatin1String("#~")) ? mixScene(lamp, colour)               // TRACK_APP_HANDS_R714: the lamp's own live colour
                                                      : warmScene(lamp, colour);      // TRACK_APP_CONTROL2_R713: light on people
    const quint32 from = lamp.kind == Laser ? laserPicture(lamp.group) : e->colourFunction(lamp.group, colour);
    Scene *source = qobject_cast<Scene *>(e->m_doc->function(from));
    if (source == nullptr)
        return Function::invalidId();
    const QString key = QStringLiteral("%1|%2|%3").arg(lamp.dmx).arg(from).arg(eyes);
    const quint32 had = m_litIds.value(key, Function::invalidId());
    if (had != Function::invalidId() && m_litFresh.contains(had) && e->m_doc->function(had) != nullptr)
        return had;
    Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    if (fxi == nullptr)
        return Function::invalidId();
    const quint32 dimmer = e->dimmerChannel(fxi);
    QList<SceneValue> values;
    QSet<quint32> set, skip;
    skip.insert(dimmer);
    if (lamp.kind != Laser)
        for (quint32 ch = 0; ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch == nullptr || qch->group() == QLCChannel::Pan || qch->group() == QLCChannel::Tilt
                || qch->group() == QLCChannel::Speed || qch->preset() == QLCChannel::SpeedPanTiltFastSlow
                || qch->preset() == QLCChannel::SpeedPanTiltSlowFast || qch->preset() == QLCChannel::BeamZoomSmallBig
                || qch->preset() == QLCChannel::BeamZoomBigSmall)
                skip.insert(ch);
        }
    int code = 0;
    const QList<SceneValue> all = source->values();
    for (const SceneValue &sv : all)
    {
        if (sv.fxi != lamp.fixture || skip.contains(sv.channel) || set.contains(sv.channel))
            continue;
        values.append(sv);
        set.insert(sv.channel);
    }
    if (set.isEmpty())
        return Function::invalidId();
    if (lamp.kind == Bars)
    {
        // a bar's colour is a code on its colour channel (the whole bar) or on each eye's own (the colour channel at nought)
        quint32 wheel = QLCChannel::invalid();
        QList<quint32> eyeCh;
        for (quint32 ch = 0; ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch == nullptr)
                continue;
            if (qch->preset() == QLCChannel::ColorRGBMixer)
                wheel = ch;
            else if (qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive))
                eyeCh << ch;
        }
        for (const SceneValue &sv : std::as_const(values))
            if (code == 0 && sv.value > 0 && (sv.channel == wheel || eyeCh.contains(sv.channel)))
                code = sv.value;
        if (code == 0)
            return Function::invalidId();
        if ((eyes & 0xFF) != 0xFF && wheel != QLCChannel::invalid() && eyeCh.count() == 8)
        {
            if (lamp.shelf)
                std::reverse(eyeCh.begin(), eyeCh.end());        // the two on the wine shelf hang turned
            values.clear();
            values.append(SceneValue(lamp.fixture, wheel, 0));
            for (int i = 0; i < 8; i++)
                values.append(SceneValue(lamp.fixture, eyeCh.at(i), (eyes & (1 << i)) != 0 ? uchar(code) : uchar(0)));
            set.insert(wheel);
            for (quint32 ch : std::as_const(eyeCh))
                set.insert(ch);
        }
    }
    if (lamp.kind != Laser)
        for (quint32 ch = 0; ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch == nullptr || set.contains(ch) || skip.contains(ch))
                continue;
            if (qch->group() == QLCChannel::Intensity || qch->group() == QLCChannel::Effect
                || qch->preset() == QLCChannel::ShutterStrobeSlowFast || qch->preset() == QLCChannel::ShutterStrobeFastSlow)
                values.append(SceneValue(lamp.fixture, ch, 0));
            else if (qch->group() == QLCChannel::Shutter)
            {
                const QList<QLCCapability *> caps = qch->capabilities();
                for (QLCCapability *cap : caps)
                    if (cap != nullptr && cap->preset() == QLCCapability::ShutterOpen)
                    {
                        values.append(SceneValue(lamp.fixture, ch, cap->min()));
                        break;
                    }
            }
        }
    Function *old = e->m_doc->function(had);
    if (old != nullptr && old->flashing())
        return had;                      // it is on: never emptied under the light
    Scene *scene = e->r497BloomScene(had, QStringLiteral("TRACK R711: control lit %1").arg(key));
    if (scene == nullptr)
        return Function::invalidId();
    for (const SceneValue &sv : std::as_const(values))
        scene->setValue(sv);
    scene->setBlendMode(Universe::ReplaceBlend);
    m_litIds.insert(key, scene->id());
    m_litFresh.insert(scene->id());
    return scene->id();
}

quint32 TrackControl::laserPicture(const QString &group) const
{
    // the animation laser's own hit needs a picture. The one that stands on it now; else one of his programmes in the
    // room's colour (still pictures, the same one all through the section); else its plain colour
    if (m_pictureMs >= 0 && e->m_doc->function(m_picture) != nullptr)
        return m_picture;
    if (e->m_blackout && onStage(Laser))
    {
        // TRACK_APP_CONTROL_R712: the engine's own is on it, under BLACKOUT's mask: that one, so that the room goes and his hit stays
        const quint32 theirs = e->m_active.value(QStringLiteral("mot:") + group, Function::invalidId());
        const Scene *scene = qobject_cast<const Scene *>(e->m_doc->function(theirs));
        if (scene != nullptr && scene->values().isEmpty() == false && e->m_funcs.value(theirs).colour.isEmpty() == false)
            return theirs;               // (one that brings its own colour: under the mask nothing else gives it one)
    }
    const QString colour = hue(group);
    QList<quint32> fits;
    const QList<TrackFuncInfo *> list = e->candidates(ENGINE_ROLE_MOTION, group);
    for (const TrackFuncInfo *info : list)
        if (info->type == int(Function::SceneType) && info->colour == colour && info->groups.count() == 1)
            fits << info->id;
    std::sort(fits.begin(), fits.end());
    if (fits.isEmpty() == false)
        return fits.at(int((qHash(e->m_trackTitle) + quint32(qMax(0, m_section))) % quint32(fits.count())));
    const quint32 plain = e->colourFunction(group, colour);
    return plain != Function::invalidId() ? plain : e->colourFunction(group, e->m_colour);
}

QString TrackControl::hue(const QString &group) const
{
    // the room's colour as this lamp shows it. White only when he has it among his tiles
    const bool white = e->m_overrideSet.contains(QStringLiteral("white")) || e->m_override == QLatin1String("white");
    QStringList tries;
    tries << e->colourShown(group) << e->colourForGroup(group, e->m_colour) << e->m_partnerPick << e->m_leftColour
          << e->m_palette;
    for (const QString &colour : std::as_const(tries))
        if (colour.isEmpty() == false && (white || colour != QLatin1String("white")) && TrackEngine::r711Banned(colour) == false
            && e->colourFunction(group, colour) != Function::invalidId())
            return colour;
    return e->m_colour;
}

QString TrackControl::partner(const QString &group) const
{
    // the look's second colour, where it may be shown: not under ONE tile of his (r498RushMasks)
    const QString own = hue(group), other = e->m_partnerPick;
    const bool white = e->m_overrideSet.contains(QStringLiteral("white"));
    if (other.isEmpty() || other == own || (e->m_override.isEmpty() == false && e->m_overrideSet.count() < 2)
        || (other == QLatin1String("white") && white == false) || TrackEngine::r711Banned(other)
        || e->colourForGroup(group, other) != other || e->colourFunction(group, other) == Function::invalidId())
        return own;
    return other;
}

bool TrackControl::safe(const QString &group, qint64 now)
{
    // may his hand light this laser now? The animation laser: the engine's own gate (never a picture that changes lit).
    // The bars (Tobias 12-25: "Den maa gerne goere noget mens de bevaeger sig"): also while the mirrors are on their way -
    // but never where the beams go through people's eyes
    const TrackGroup &g = e->m_groups[group];
    if (g.lasers == false && g.patternDevice == false)
        return true;
    if (g.patternDevice)
        return e->r507SafeClosed(group) == false;
    bool mine = false;
    if (barsSafe(group, now, &mine))
        return mine;                         // TRACK_APP_CONTROL2_R713: ROOF and LIFT hold them themselves
    if (e->m_position.contains(group) == false || starts())
        return false;                        // nobody has aimed them yet (R719: over the start scene only when CONTROL has: mirrors2())
    Mirrors &m = m_mirrors[group];
    if (m.lost)
        return false;
    if (e->m_riseStage == 3 && e->m_riseGroup == group)
        return true;                         // "rejsen-op": the engine has them lit on their way up through the room, as he chose
    const qint64 moved = now - e->m_r503AimMs.value(group, -1000000);
    const int under = underHome(group);
    if (under == NoHome)
        return e->r507SafeClosed(group) == false && moved >= CONTROL_MIRROR_MS;       // nothing to measure from: when they stand
    if (tooLow(under))
    {
        // lower than the engine may take them: only where his own BARS aim has put them, and when they stand there
        const quint32 his = e->r552HomeFor(group);
        if (his != Function::invalidId() && qAbs(under - underHome(group, his)) <= 1)
            return moved >= CONTROL_MIRROR_MS && e->r507SafeClosed(group) == false;
        m.lowMs = now;
        return false;
    }
    return now - m.lowMs >= CONTROL_FAR_MS;  // (from down there the motors take their time)
}

bool TrackControl::tooLow(int under) const
{
    // his rule for the bars: never under home below 60 % ENERGY, and never more than 24 units under it
    return under != NoHome && under > (starts() || e->m_faderReal < 0.60 ? 0 : CONTROL_UNDER);
}

int TrackControl::underHome(const QString &group, quint32 aim) const
{
    // how far under home the lowest of these bars is told to stand (a bigger tilt is down): on the DMX now, or in this aim
    int most = NoHome;
    if (aim != Function::invalidId())
    {
        const Scene *scene = qobject_cast<const Scene *>(e->m_doc->function(aim));
        const QList<SceneValue> values = scene != nullptr ? scene->values() : QList<SceneValue>();
        for (const SceneValue &sv : values)
            for (const Lamp &lamp : std::as_const(m_lamps))
                if (lamp.home >= 0 && lamp.group == group && lamp.fixture == sv.fxi && lamp.tilt == sv.channel)
                    most = qMax(most, int(sv.value) - lamp.home);
        return most;
    }
    const QList<Universe *> ua = e->m_doc->inputOutputMap()->claimUniverses();
    for (const Lamp &lamp : std::as_const(m_lamps))
    {
        const Fixture *fxi = lamp.home >= 0 && lamp.group == group ? e->m_doc->fixture(lamp.fixture) : nullptr;
        if (fxi != nullptr && fxi->universe() < quint32(ua.count()) && ua.at(int(fxi->universe())) != nullptr)
            most = qMax(most, int(ua.at(int(fxi->universe()))->preGMValue(int(fxi->address() + lamp.tilt))) - lamp.home);
    }
    e->m_doc->inputOutputMap()->releaseUniverses(false);
    return most;
}

bool TrackControl::lampOn(const Lamp &lamp) const
{
    return lamp.kind == Laser ? e->aniControlOn() : e->m_groupOff.contains(lamp.group) == false;      // TRACK_APP_LASERSWITCH_R712
}

bool TrackControl::soloed(const Lamp &lamp) const
{
    // SOLO is on and this lamp is not in it: what the whole room does (the landing, WIND UP) is not for it. A pad is
    // (TRACK_APP_CONTROL2_R713: under FLIP it is)
    return flippedNow() == false && e->m_r707On && e->m_r707Keys.isEmpty() == false && e->m_r707Keys.contains(lamp.group) == false;
}

qreal TrackControl::reach(qreal x, qreal y, qreal a, qreal b) const
{
    return std::hypot((x - a) * roomShape, y - b);
}

int TrackControl::countOf(int kind) const
{
    int n = 0;
    for (const Lamp &lamp : m_lamps)
        if (lamp.kind == kind)
            n++;
    return n;
}

bool TrackControl::onStage(int kind) const
{
    // the engine has this lamp type lit in the section that plays
    return std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [this, kind](const Lamp &p) {
        return p.kind == kind && e->m_cast.contains(p.group); });
}

int TrackControl::walk(int kind)
{
    return kind == Bars || kind == Strobes ? toAndFro(m_step[kind]++, countOf(kind)) : -1;
}

/* =====================================================================
 *  The pads
 * ===================================================================== */

void TrackControl::hit(int kind, qreal at, bool loop, int place, bool pale)
{
    if (kind >= PlaceBack)
    {
        strike(kind, at, loop, place, pale); // TRACK_APP_CONTROL2_R713
        return;
    }
    QString group;
    for (const Lamp &lamp : std::as_const(m_lamps))
        if (lamp.kind == kind && lampOn(lamp))
            group = lamp.group;
    if (group.isEmpty())
        return;
    Hit h;
    h.kind = kind;
    h.place = place == -2 ? walk(kind) : place;
    h.at = at;
    h.longOne = quiet();
    h.colour = hue(group);
    h.white = loop == false ? -1 : pale ? 1 : 0;         // TRACK_APP_WHITE_R718
    m_hits.append(h);
    while (m_hits.count() > 80)
        m_hits.removeFirst();
    if (kind == Laser)
        m_pictureUsed = at;
    if (loop == false)
    {
        Played p;
        p.at = grid(e->m_clock.elapsed()) - (played(e->m_clock.elapsed()) - at) - lateBeats();
        p.kind = kind;
        p.place = h.place;
        heard(p);
        listen();
        giveBeat();
    }
    emit e->controlHit(QLatin1String(kindNames[kind]), loop, int((h.longOne ? 2.88 : 0.85) * beatMs()));
}

bool TrackControl::holding(int key) const
{
    // a finger on the page (it says so once a second) or a button of his controller
    return m_buttons.contains(key) || m_buttons2.contains(key) || phoneHolds(key)
        || (m_fingers.contains(key) && e->m_clock.elapsed() - m_fingers.value(key) <= CONTROL_HAND_MS);
}

bool TrackControl::pressed(int key, bool button)
{
    // "still held" is the same call as the press. What he holds may have ended by itself meanwhile (WIND UP on the drop, a
    // deck that stopped, SHOW OFF): then the finger that is still there says nothing new until it has been lifted. (A
    // controller says it once: always a press)
    const qint64 now = e->m_clock.elapsed();
    const bool still = button == false && fingers().contains(key) && now - fingers().value(key) <= fingerMost();
    if (button)
        buttons(key).insert(key);
    else
        fingers().insert(key, now);          // (the page's, or a phone's: R713)
    return still == false;
}

bool TrackControl::lifted(int key, bool button)
{
    // both hands on one thing, one on the screen and one on the controller: it is let go when the last one leaves
    if (button)
        buttons(key).remove(key);
    else
        fingers().remove(key);
    return holding(key) == false;
}

void TrackControl::pad(const QString &type, bool down, bool button, bool still)
{
    const int kind = kindOf(type);
    if (kind < 0)
        return;
    const qint64 now = e->m_clock.elapsed();
    if (down == false)
    {
        if (lifted(kind, button) && m_held.remove(kind) > 0)
            tell(false);
        return;
    }
    if (pressed(kind, button) == false || ready() == false || stalled(now) || (kind < PlaceBack ? types(true) : placesThere(true)).contains(type) == false)
        return;                              // "still held", or nothing to play on (a deck that stands still has no beat to give
                                             // the room back on). Held already by the other hand: another hit
    wake();
    const qreal at = played(now);
    Held h;
    h.since = at;
    h.heardMs = now;
    m_held.insert(kind, h);
    m_topPads.insert(kind);                  // TRACK_APP_ONTOP_R717
    // he plays on: the room is not given back between two taps of one run (out and in again it would blink with his hits)
    const qreal gap = at - m_tapAt;
    m_tapAt = at;
    m_tapGap = gap > CONTROL_PLAYS_ON ? 0.0 : qMax(m_tapGap, gap);
    if (still == false)
        hit(kind, at, false);
    frame();
    const int row = kind < PlaceBack ? kind : int(Kinds) + kind - PlaceBack;
    if (at - m_padLogged[row] > 8.0)         // one row for a burst of taps
        log(QStringLiteral("pad:") + type);
    m_padLogged[row] = at;
    tell(false);
}

/* =====================================================================
 *  Giving back: what he did rings out, and the engine has the room again on the beat
 * ===================================================================== */

void TrackControl::giveBeat()
{
    // (after a run of taps: once the next one would have come)
    m_backWait = m_tapGap > 0.0 ? m_tapGap + 0.3 : 0.0;
    if (quiet())
        giveOne(qMax(0.25, m_backWait));     // a break's long swell: the next 1
    else
        m_backBeat = played(e->m_clock.elapsed());
}

void TrackControl::giveOne(qreal least)
{
    m_backOne = played(e->m_clock.elapsed());
    m_backLeast = least;
}

void TrackControl::giveBack()
{
    // ALL AUTO: what goes on by itself ends as if he had tapped it off, and nothing waits any more
    waitClear();
    if (againOn())
        again();
    if (m_ball.on && m_ball.leaving == false)
        ball();
    giveBack2();                             // TRACK_APP_CONTROL2_R713
    pullOff();                               // TRACK_APP_NEXT_R714
    giveBack3();                             // TRACK_APP_HANDS_R714
    setOnTop(false);                         // TRACK_APP_ONTOP_R717
    setWhite(false);                         // TRACK_APP_WHITE_R718
}

bool TrackControl::busy() const { return m_held.isEmpty() == false || (m_touch.on && m_touch.down); }

bool TrackControl::resting() const { return busy() || m_backBeat >= 0.0 || m_backOne >= 0.0 || m_backAt >= 0.0; }

void TrackControl::land(bool outwards, bool own)
{
    // the landing: the whole room once - from everywhere, or out from the DJ
    // (TRACK_APP_CONTROLSTART_R719: over the start scene there is no show to land: it is back on this beat as it stands. Only a bang of his own)
    m_land.on = own || starts() == false;
    m_land.his = own;                        // TRACK_APP_WHITE_R718
    m_land.soft = false;
    m_land.out = outwards;
    m_land.at = played(e->m_clock.elapsed());
    m_backBeat = m_backOne = m_backAt = -1.0;    // the taps before it are over
}

/* =====================================================================
 *  DARK TO THE 1
 * ===================================================================== */

void TrackControl::dark(bool down, bool button)
{
    const qint64 now = e->m_clock.elapsed();
    if (down == false)
    {
        if (lifted(FingerDark, button) && m_dark.on)
        {
            m_dark.held = false;
            if (dropIn(now) >= 0.5)
                m_dark.to = m_beats + m_toNext;              // TRACK_APP_LANDDROP_R726: the light is back on the drop, not a bar before it
        }
        return;
    }
    if (pressed(FingerDark, button) == false || (m_dark.on && m_dark.held))
        return;                              // "still held"
    if (m_dark.on)
    {
        m_dark.on = false;                   // tapped again in the dark: light back at once
        frame();
        log(QStringLiteral("dark-off"));
        tell(false);
        return;
    }
    if (ready() == false || stalled(now))
        return;
    wake();
    m_dark.on = m_dark.held = true;
    m_dark.at = played(now);
    // tapped in the bar's last half beat it takes the 1 after - but never a drop's first bar: a finger that is a little late
    // before a drop means the drop (a dark that shall go over it is held from before)
    m_dark.drop = m_next == QLatin1String("drop") && m_toNext == 1 && within(now) >= 0.5;
    m_dark.to = dropIn(now) >= 0.5 ? m_beats + m_toNext : -1.0;      // TRACK_APP_LANDDROP_R726
    m_land.on = false;
    frame();
    log(QStringLiteral("dark"));
    tell(false);
}

bool TrackControl::darkLands(bool one, bool first, qreal at) const
{
    // on this beat? (tapped in the last half beat before a drop: the drop itself, whoever knew that it was coming)
    if (m_dark.on == false)
        return false;
    const bool intoDrop = one && first && isDrop(m_state) && at - m_dark.at < 0.5;
    if (m_dark.to >= 0.0)                    // TRACK_APP_LANDDROP_R726: the drop it was tapped before (a DJ who loops in front of it: the 1 it would have come on)
        return intoDrop || (m_dark.held == false && ((one && at >= m_dark.to - 0.5) || at >= m_dark.to + 4.0));
    return intoDrop || (m_dark.held == false && ((one && at - m_dark.at >= 0.5) || at - m_dark.at >= CONTROL_LONGEST + 4.0));
}

bool TrackControl::isDropNext() const { return isDrop(m_next) && isDrop(m_state) == false && m_toNext > 0; }

qreal TrackControl::dropIn(qint64 now) const
{
    const qreal left = isDropNext() && stalled(now) == false ? m_toNext - within(now) : -1.0;
    return left <= CONTROL_TO_DROP ? left : -1.0;
}

bool TrackControl::darkDrop() const
{
    // (the word over the count: only when it goes on over a 1)
    return m_dark.on && m_dark.to >= 0.0 && isDropNext() && m_beats + m_toNext <= m_dark.to + 0.5;
}

int TrackControl::windLands(bool one, qreal at) const
{
    if (m_wind.on == false)
        return 0;
    const qreal past = at - (m_wind.at + m_wind.beats);
    const bool drop = m_wind.let < -1.5;
    const bool let = m_wind.held == false && m_wind.let >= 0.0 && at - m_wind.let >= 0.3;
    const bool late = m_wind.drop ? past >= CONTROL_LATE - 0.01 : past >= -0.01;
    return drop ? 2 : (one && (let || late)) || at - m_wind.at > m_wind.beats + 12.0 ? 1 : 0;
}

void TrackControl::lands(int beatInBar)
{
    // TRACK_APP_CONTROL_R712: the beat that is about to be drawn is the one DARK or WIND UP lands on. A BLACKOUT that stands
    // lets go with it, before the engine draws, so that the whole room is back on that very beat, with all the engine has for
    // a landing; until drawn() the room is held dark by what lands. Not one that a finger or a pad holds down: there the
    // landing is a hit of the whole room, and black again. Nor DROP HIT's own dark
    if (m_awake == false || e->m_blackout == false || e->m_hitDark || e->r712BoHeld())
        return;
    const bool one = beatInBar == 0;
    const int bar = beatInBar <= m_inBar ? m_bar + 1 : m_bar;
    const qreal at = m_beats + 1;            // (as drawn() counts it)
    if (darkLands(one, m_secBar < 0 || m_secBar == bar, at) == false && windLands(one, at) == 0)
        return;
    m_logs << QStringLiteral("blackout-lets-go");
    e->r712Undark();
}

void TrackControl::blackout(bool on)
{
    // TRACK_APP_CONTROL_R712: setBlackout(), the flag turned and the masks not yet
    if (on == false)
        return;
    m_land.on = false;                       // what a landing leaves behind is the room's light: it goes with the room
    m_wasSection = m_section;
    for (Zoom &z : m_zooms)
    {
        // the engine has no zoom under BLACKOUT, and its mask sends the motor to nought: what it had stays for his hits
        const int now = z.on ? -1 : dmxNow(z.fixture, z.channel);
        const qreal theirs = z.on ? zoomTheirs(z) : -1.0;
        z.was = now >= 0 ? (z.turned ? 255 - now : now) : theirs;
    }
    if (m_awake)
        zooms(e->m_clock.elapsed());         // now, not in the next frame: the masks are a moment away
}

int TrackControl::darkBeats() const
{
    if (m_dark.on == false)
        return 0;
    const qint64 now = e->m_clock.elapsed();
    if (m_dark.to > played(now))
        return qMax(1, int(std::ceil(m_dark.to - played(now) - 0.001)));     // TRACK_APP_LANDDROP_R726
    qreal left = 4.0 - m_inBar - within(now);
    if (m_dark.drop == false && played(now) - m_dark.at + left < 0.5)
        left += 4.0;                         // tapped in the bar's last half beat: the 1 after the next
    return qMax(1, int(std::ceil(left - 0.001)));
}

/* =====================================================================
 *  AGAIN: it always listens; the length comes from what was played
 * ===================================================================== */

void TrackControl::heard(const Played &p)
{
    m_heard.append(p);
    m_heard.last().white = m_white;          // TRACK_APP_WHITE_R718: it comes round as he played it
    while (m_heard.isEmpty() == false && (m_heard.first().at < p.at - 21.0 || m_heard.count() > 400))
        m_heard.removeFirst();
}

void TrackControl::listen()
{
    if (m_loopL > 0)
        return;
    QVector<Played> hits, strokes;
    for (const Played &p : std::as_const(m_heard))
        (p.what == 1 ? strokes : hits).append(p);
    const QVector<Played> &all = hits.isEmpty() ? strokes : hits;
    m_cand.clear();
    m_candL = 0;
    if (all.isEmpty())
        return;
    int first = int(all.count()) - 1;
    while (first > 0 && all.at(first).at - all.at(first - 1).at < 4.6)
        first--;
    const qreal from = all.at(first).at, last = all.last().at, span = last - from;
    int length = span < 3.9 ? 4 : span < 7.9 ? 8 : span < 12.5 ? 8 : 16;
    // the same thing twice in a row is one loop, not two
    auto name = [](const Played &p, int len) {
        const qreal f = p.at / len - std::floor(p.at / len);
        return (p.what == 0 ? p.kind : 9) * 1000 + int(std::floor(f * len * 4 + 0.5)) % (len * 4) + (p.white ? 1000000 : 0);      // (R718: once in colour and once white is not twice the same)
    };
    for (int len = 4; len <= 8; len += 4)
    {
        if (len >= length && span <= len + 0.5)
            continue;
        const qreal end = last + 0.12;
        QSet<int> now, before;
        for (int i = first; i < all.count(); i++)
        {
            if (all.at(i).at > end - len)
                now.insert(name(all.at(i), len));
            else if (all.at(i).at > end - 2 * len)
                before.insert(name(all.at(i), len));
        }
        int same = 0;
        for (int n : std::as_const(now))
            if (before.contains(n))
                same++;
        if (now.isEmpty() == false && before.count() > 1 && same >= 0.7 * qMax(now.count(), before.count()))
        {
            length = len;
            break;
        }
    }
    const qreal origin = 4.0 * m_secBar, end = last + 0.12;
    for (Played p : std::as_const(m_heard))
    {
        if (p.at <= end - length || p.at < from - 0.2)
            continue;
        const qreal at = p.what == 1 ? p.at : std::floor(p.at * 4.0 + 0.5) / 4.0;      // a hit goes round on the nearest sixteenth
        p.in = std::fmod(std::fmod(at - origin, qreal(length)) + length, qreal(length));
        m_cand.append(p);
    }
    m_candL = length;
    m_candAt = played(e->m_clock.elapsed());
}

void TrackControl::again()
{
    const qint64 now = e->m_clock.elapsed();
    if (m_loopL > 0)
    {
        m_loopL = m_candL = 0;
        m_loop.clear();
        m_cand.clear();
        m_heard.clear();
        m_restKinds = m_loopKinds;           // the engine has these lamp types again on the next 1; the others never stopped
        m_restAt = played(now);
        m_loopKinds.clear();
        m_ghost.on = false;
        frame();
        log(QStringLiteral("again-off"));
        tell(false);
        return;
    }
    if (m_candL <= 0 || ready() == false)
        return;
    wake();
    m_loop = m_cand;
    m_loopL = m_candL;
    m_loopSince = played(now);           // TRACK_APP_NEWPLAY_R725
    m_loopFrom = m_ran = grid(now);
    m_loopKinds.clear();
    m_restKinds.clear();
    for (const Played &p : std::as_const(m_loop))
        if (p.what == 0)
            m_loopKinds.insert(p.kind);
    m_backBeat = m_backOne = m_backAt = -1.0;
    frame();
    log(QStringLiteral("again:%1").arg(m_loopL / 4));
    tell(false);
}

void TrackControl::loopRun(qreal from, qreal to)
{
    if (m_loopL <= 0 || to <= from)
        return;
    const qreal origin = 4.0 * m_secBar, at = played(e->m_clock.elapsed());
    const QVector<Played> loop = m_loop;
    for (const Played &p : loop)
    {
        qreal t = std::floor((from - origin) / m_loopL) * m_loopL + origin + p.in;
        if (t <= from)
            t += m_loopL;
        for (; t <= to; t += m_loopL)
        {
            if (t <= m_loopFrom + 0.05)
                continue;
            if (p.what == 0)
                hit(p.kind, at - (to - t), true, p.place, p.white);
            else if (p.what == 2)
                wave(p.x, p.y, p.dx, p.dy, p.fast, true, p.white);
            else
            {
                m_ghost.on = true;
                m_ghost.x = p.x;
                m_ghost.y = p.y;
                m_ghost.till = at + 0.6;
                m_ghost.white = p.white;         // TRACK_APP_WHITE_R718
            }
        }
    }
}

int TrackControl::againBars() const { return (m_loopL > 0 ? m_loopL : m_candL) / 4; }

QVariantList TrackControl::againMarks() const
{
    QVariantList out;
    const int length = m_loopL > 0 ? m_loopL : m_candL;
    if (length <= 0)
        return out;
    const QVector<Played> &list = m_loopL > 0 ? m_loop : m_cand;
    qreal stroke = -9.0;
    for (const Played &p : list)
    {
        QVariantMap m;
        if (p.what == 1)
        {
            if (out.isEmpty() == false && p.in >= stroke && p.in - stroke < 0.25)
            {
                QVariantMap was = out.last().toMap();
                if (was.value(QStringLiteral("k")) == QLatin1String("touch"))
                {
                    was.insert(QStringLiteral("w"), qMin(1.0, p.in / length - was.value(QStringLiteral("t")).toDouble() + 0.12 / length));
                    out.last() = was;
                    stroke = p.in;
                    continue;
                }
            }
            stroke = p.in;
            m.insert(QStringLiteral("w"), 0.25 / length);
        }
        m.insert(QStringLiteral("t"), p.in / length);
        m.insert(QStringLiteral("k"), p.what == 1 ? QStringLiteral("touch") : p.what == 2 ? QStringLiteral("throw")
                                                  : nameOf(p.kind));
        out.append(m);
    }
    return out;
}

qreal TrackControl::againPos() const
{
    const int length = m_loopL > 0 ? m_loopL : m_candL > 0 ? m_candL : 4;
    const qreal at = std::fmod(grid(e->m_clock.elapsed()) - 4.0 * m_secBar, qreal(length));
    return qBound(0.0, (at < 0.0 ? at + length : at) / length, 1.0);
}

/* =====================================================================
 *  The surface: TOUCH and THROW
 * ===================================================================== */

void TrackControl::touch(int phase, qreal x, qreal y)
{
    const qint64 now = e->m_clock.elapsed();
    x = qBound(0.0, x, 1.0);
    y = qBound(0.0, y, 1.0);
    if (phase == 0 || (phase == 1 && (m_touch.on == false || m_touch.down == false)))
    {
        if (phase == 1 || ready() == false || stalled(now))
            return;                          // (a move nobody began: the finger was let go for him)
        wake();
        m_touch.on = m_touch.down = true;
        m_touch.knob = false;
        touched3();                          // TRACK_APP_HANDS_R714: what page 3 had on the heads is over
        m_touch.two = m_pointing;            // TRACK_APP_CONTROL2_R713: page 2's surface, and whose finger it is
        m_touch.hand = m_hand;
        m_touch.late = lateBeats();
        m_touch.x = x;
        m_touch.y = y;
        m_touch.wrote = -1.0;
        m_touch.heardMs = now;
        frame();
        log(m_touch.two ? QStringLiteral("point") : QStringLiteral("touch"));
        tell(true);
        tell(false);
        return;
    }
    if (m_touch.on == false || m_touch.down == false || m_touch.hand != m_hand || m_touch.two != m_pointing)
        return;                              // (the finger that came last has the light)
    m_touch.heardMs = now;
    if (phase == 1)
    {
        if (x == m_touch.x && y == m_touch.y)
            return;
        m_touch.x = x;
        m_touch.y = y;
        frame();
        return;
    }
    m_touch.down = false;                    // the light stays where he left it till the next 1
    m_touch.up = played(now);
    giveOne(0.25);
    listen();
    tell(true);
    tell(false);
}

void TrackControl::knob(bool vertical, qreal v)
{
    // two knobs of a controller are a finger that never lifts: a second without a move and it is let go
    if (m_touch.on && m_touch.down && m_touch.knob == false)
        return;                              // his finger is on the screen
    const qreal x = vertical ? m_touch.x : v, y = vertical ? v : m_touch.y;
    if (m_touch.on && m_touch.down)
        touch(1, x, y);
    else
        touch(0, x, y);
    m_touch.knob = m_touch.on && m_touch.down;
}

void TrackControl::midi(const QString &what, bool down)
{
    // a controller's button: held as long as it is down, and nobody has to say "still held" (it lets go when it is let go,
    // unlearned or unplugged)
    if (midi2(what, down) || hand3(what, down))
        return;                              // TRACK_APP_CONTROL2_R713, TRACK_APP_HANDS_R714
    if (kindOf(what) >= 0)
        pad(what, down, true);
    else if (what == QLatin1String("dark"))
        dark(down, true);
    else if (what == QLatin1String("wind"))
        wind(down, true);
    else if (what == QLatin1String("white"))
        whiteKey(down ? 0 : 2, HandButton, 0);           // TRACK_APP_WHITE_R718
    else if (down == false)
        return;
    else if (what == QLatin1String("again"))
        again();
    else if (what == QLatin1String("midnight"))
        midnightTap();                       // TRACK_APP_MIDNIGHT_R717
    else if (what == QLatin1String("count-in"))
        midnightIn();
    else if (what == QLatin1String("on-top"))
        setOnTop(m_onTop == false);          // TRACK_APP_ONTOP_R717
    else if (what == QLatin1String("ball"))
        ball();
    else if (what == QLatin1String("wait"))
        wait();
    else if (what == QLatin1String("the1"))
        waitNow();
    else if (what == QLatin1String("clear"))
        waitClear();
    else if (what.startsWith(QLatin1String("throw-")))
        throwWay(what.mid(6));
}

void TrackControl::throwWay(const QString &way)
{
    // a button on the controller: from the wall behind, right across the room
    if (way == QLatin1String("away"))
        throwLight(0.5, 0.0, 0.0, 3.0, true);
    else if (way == QLatin1String("back"))
        throwLight(0.5, 1.0, 0.0, -3.0, true);
    else if (way == QLatin1String("left"))
        throwLight(1.0, 0.5, -3.0, 0.0, true);
    else if (way == QLatin1String("right"))
        throwLight(0.0, 0.5, 3.0, 0.0, true);
}

void TrackControl::throwLight(qreal x, qreal y, qreal dx, qreal dy, bool fast)
{
    m_touch.on = m_touch.down = false;       // the flick was the letting go
    if (ready() == false || stalled(e->m_clock.elapsed()) || (dx == 0.0 && dy == 0.0) || std::isfinite(dx) == false || std::isfinite(dy) == false)
    {
        giveOne(0.25);
        return;
    }
    wake();
    wave(qBound(0.0, x, 1.0), qBound(0.0, y, 1.0), dx * roomShape, dy, fast, false);
    frame();
    log(QStringLiteral("throw"));
    tell(true);
    tell(false);
}

void TrackControl::wave(qreal x, qreal y, qreal dx, qreal dy, bool fast, bool loop, bool pale)
{
    const qreal at = played(e->m_clock.elapsed()), l = std::hypot(dx, dy);
    if (l < 1e-9)
        return;
    Wave w;
    w.x = x;
    w.y = y;
    w.dx = dx / l;
    w.dy = dy / l;
    w.len = 0.0;
    for (int c = 0; c < 4; c++)
        w.len = qMax(w.len, (qreal(c & 1) - x) * roomShape * w.dx + (qreal(c >> 1) - y) * w.dy);
    w.len = qMax(0.05, w.len);
    w.at = at;
    w.beats = std::ceil(at + (fast ? 0.7 : 1.5)) - at;       // it starts at once and reaches the far wall on a beat
    w.loop = loop;
    w.white = pale;                          // TRACK_APP_WHITE_R718
    m_waves.append(w);
    while (m_waves.count() > 12)
        m_waves.removeFirst();
    if (loop == false)
    {
        Played p;
        p.at = grid(e->m_clock.elapsed()) - lateBeats();
        p.what = 2;
        p.x = x;
        p.y = y;
        p.dx = dx;
        p.dy = dy;
        p.fast = fast;
        heard(p);
        listen();
        m_backAt = qMax(m_backAt, at + w.beats);
    }
    emit e->controlWave(x, y, x + w.dx * w.len / roomShape, y + w.dy * w.len, int(w.beats * beatMs()), loop);
}

QVariantMap TrackControl::spot() const
{
    QVariantMap m;
    if (m_touch.on || m_ghost.on)
    {
        m.insert(QStringLiteral("x"), m_touch.on ? m_touch.x : m_ghost.x);
        m.insert(QStringLiteral("y"), m_touch.on ? m_touch.y : m_ghost.y);
        m.insert(QStringLiteral("down"), m_touch.on && m_touch.down);
        m.insert(QStringLiteral("page"), m_touch.on && m_touch.two ? 2 : 1);     // (R713)
        m.insert(QStringLiteral("pool"), poolNow());         // TRACK_APP_CONTROL_R712: how big its light is
    }
    return m;
}

/* =====================================================================
 *  The heads turn to his finger: the nearest two or three, together, by trackaim.h - as fast as the motors go and no faster,
 *  so that how far each still has to swing is known. In a long swing they glow, on the spot they are full. When he lets go
 *  they are the engine's again on the 1, low until they are back where it has them.
 * ===================================================================== */

TrackControl::Turn *TrackControl::turnOf(quint32 fixture)
{
    for (Turn &t : m_turns)
        if (t.fixture == fixture)
            return &t;
    return nullptr;
}

bool TrackControl::standsAt(const Turn &t, double *pan, double *tilt) const
{
    // what goes out to the head now
    Fixture *fxi = e->m_doc != nullptr ? e->m_doc->fixture(t.fixture) : nullptr;
    if (fxi == nullptr)
        return false;
    bool known = false;
    const QList<Universe *> ua = e->m_doc->inputOutputMap()->claimUniverses();
    if (fxi->universe() < quint32(ua.count()) && ua.at(int(fxi->universe())) != nullptr)
    {
        const Universe *u = ua.at(int(fxi->universe()));
        const int at = int(fxi->address());
        const bool pf = t.panFine != QLCChannel::invalid(), tf = t.tiltFine != QLCChannel::invalid();
        *pan = 256.0 * u->preGMValue(at + int(t.pan)) + (pf ? u->preGMValue(at + int(t.panFine)) : 0);
        *tilt = 256.0 * u->preGMValue(at + int(t.tilt)) + (tf ? u->preGMValue(at + int(t.tiltFine)) : 0);
        known = true;
    }
    e->m_doc->inputOutputMap()->releaseUniverses(false);
    return known;
}

void TrackControl::turning(QSet<quint32> *heads) const
{
    for (const Turn &t : m_turns)
        if (t.on)
            heads->insert(t.fixture);
    if (m_ball.on)
        for (quint32 f : m_ball.heads)
            heads->insert(f);
}

void TrackControl::turnTell()
{
    QSet<quint32> heads;
    if (e->m_r493DiscoPhase != 0)
        for (quint32 f : std::as_const(e->m_r493DiscoFx))
            heads.insert(f);
    turning(&heads);
    if (heads != e->m_r493Yield)
        e->r493YieldHeads(heads);
}

/* =====================================================================
 *  TRACK_APP_FOLLOW_R728 (Tobias 12-27: "at alle movingheads måske burde pre-aime, altså følge min finger på afstand i mørke, indtil
 *  fingeren kommer tæt på"). The two or three nearest light, as ever. ON TOP off: all the others go with his finger too, dark, also
 *  one a pillar hides from it: when he comes to them they stand right, and their light comes up. ON TOP on: the show runs on, and only
 *  the two next ones on his way (the nearest when he stands) go dark and make ready. No head at his finger is lit before it has come to
 *  him. Finger off: those that only followed go home at once, in the dark, so that they are there on the 1
 * ===================================================================== */

bool TrackControl::atHand(const Lamp &p) const
{
    return p.kind == Heads && std::any_of(m_turns.constBegin(), m_turns.constEnd(), [&p](const Turn &t) { return t.fixture == p.fixture && t.on && t.hand != HandNot; });
}

void TrackControl::follows(qint64 now, bool down, QSet<int> *chosen)
{
#if CONTROL_AIMS
    // `chosen` holds everybody who has an aim: those at his finger, and those that stand or play somewhere else (m_aims)
    QList<QPair<double, int> > next;
    double x = 0.0, y = 0.0;
    m_follow.soon(FOLLOW_SEES, FOLLOW_SEES_WAY, &x, &y);
    for (int i = 0; i < m_turns.count(); i++)
    {
        Turn &t = m_turns[i];
        if (chosen->contains(i))
        {
            t.hand = m_aims.contains(i) ? HandNot : HandLit;
            continue;
        }
        bool may = down && e->r493DiscoHolds(t.fixture) == false && ((m_ball.on || m_ball.homing) && m_ball.heads.contains(t.fixture)) == false;
        for (const Lamp &lamp : std::as_const(m_lamps))
            if (lamp.fixture == t.fixture && (lampOn(lamp) == false || full(lamp.group)))
                may = false;
        if (may == false)
            continue;
        double away = trackAimAway(t.dmx, x, y) * TRACK_AIM_WIDE + (trackAimSees(t.dmx, x, y) ? 0.0 : FOLLOW_HIDDEN);
        if (t.on && t.hand != HandNot)
            away -= now - t.sinceMs < FOLLOW_LEAST_MS ? 100.0 : FOLLOW_STAYS;
        next << qMakePair(away, i);
    }
    std::sort(next.begin(), next.end());
    // (ON TOP: a head that has just been taken out of the show is not given back at once: it would flicker between the two)
    const int most = m_onTop == false ? int(next.count()) : now - m_follow.since() >= FOLLOW_WAITS_MS ? FOLLOW_NEXT : 0;
    const int all = m_onTop == false ? int(m_turns.count()) : FOLLOW_MOST;
    for (int k = 0; k < next.count() && chosen->count() < all && (k < most || next.at(k).first < -50.0); k++)
    {
        Turn &t = m_turns[next.at(k).second];
        t.hand = HandFollows;
        t.open = 0.0;
        chosen->insert(next.at(k).second);
    }
#else
    Q_UNUSED(now);
    Q_UNUSED(down);
    Q_UNUSED(chosen);
#endif
}

#if CONTROL_AIMS
static double beamAngle(int dmx, double pan, double tilt, double pan2, double tilt2)
{
    // degrees between two aims of one head
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return 0.0;
    double b = 0.0, o = 0.0, b2 = 0.0, o2 = 0.0;
    trackAimLook(*h, pan, tilt, &b, &o);
    trackAimLook(*h, pan2, tilt2, &b2, &o2);
    b = trackAimRad(b); o = trackAimRad(o); b2 = trackAimRad(b2); o2 = trackAimRad(o2);
    const double c = std::sin(o) * std::sin(o2) * std::cos(b - b2) + std::cos(o) * std::cos(o2);
    return trackAimDeg(std::acos(qBound(-1.0, c, 1.0)));
}
#endif

bool TrackControl::followAim(int i, Turn &t, double x, double y, int *pan16, int *tilt16) const
{
#if CONTROL_AIMS
    // a head at his finger aims where he is a moment from now: a little ahead makes up for the braking; one that has a long way to go
    // meets him where he will be when it gets there
    double lead = FOLLOW_LEAD;
    if (t.ready == false)
    {
        if (aimNow(i, t, x, y, pan16, tilt16) == false)
            return false;
        lead = qBound(FOLLOW_LEAD, qMax(qAbs(*pan16 - t.panNow) / 65536.0 * TRACK_AIM_PAN / FOLLOW_PAN,
                                        qAbs(*tilt16 - t.tiltNow) / 65536.0 * TRACK_AIM_TILT / FOLLOW_TILT), FOLLOW_LEAD_MOST);
    }
    double sx = x, sy = y;
    m_follow.soon(m_follow.speed() > 0.0 ? lead : 0.0, FOLLOW_LEAD_WAY, &sx, &sy);
    if (t.hand == HandFollows && t.shine <= 0.0 && trackAimAway(t.dmx, x, y) * TRACK_AIM_WIDE > FOLLOW_AWAY)
        return trackFollowAt(t.dmx, sx, sy, t.panNow, t.tiltNow, pan16, tilt16);         // in the dark, and he is not here yet: room for the pan
    return aimNow(i, t, sx, sy, pan16, tilt16);
#else
    Q_UNUSED(i); Q_UNUSED(t); Q_UNUSED(x); Q_UNUSED(y); Q_UNUSED(pan16); Q_UNUSED(tilt16);
    return false;
#endif
}

void TrackControl::followShine(Turn &t, double x, double y, double dt) const
{
#if CONTROL_AIMS
    int pan = 0, tilt = 0;
    if (trackAimAt(t.dmx, x, y, &pan, &tilt, int(t.panNow), int(t.tiltNow)) == false)
        return;
    t.off = beamAngle(t.dmx, t.panNow, t.tiltNow, pan, tilt);
    t.ready = t.ready ? t.off < FOLLOW_OUT : t.off <= FOLLOW_ON;
    const qreal want = t.hand == HandLit && t.ready ? trackFollowLight(t.off) : 0.0;
    t.shine = want > t.shine ? qMin(want, t.shine + dt / FOLLOW_COMES) : qMax(want, t.shine - dt / FOLLOW_GOES);
    if (t.ready == false)
        t.shine = 0.0;                       // (it has to turn over: not lit)
#else
    Q_UNUSED(t); Q_UNUSED(x); Q_UNUSED(y); Q_UNUSED(dt);
#endif
}

void TrackControl::turns(qint64 now)
{
#if CONTROL_AIMS
    const double dt = m_turnMs < 0 ? 0.01 : qBound(0.0, double(now - m_turnMs) / 1000.0, 0.1);
    m_turnMs = now;
    const bool finger = m_touch.on, spot = finger || m_ghost.on;
    // the heads this rig has, with their channels (made once a rig)
    if (m_turns.isEmpty())
        for (const Lamp &lamp : std::as_const(m_lamps))
        {
            Fixture *fxi = lamp.kind == Heads ? e->m_doc->fixture(lamp.fixture) : nullptr;
            if (fxi == nullptr || fxi->universe() != 0 || trackAimKnows(lamp.dmx) == false)
                continue;
            Turn t;
            t.fixture = lamp.fixture;
            t.dmx = lamp.dmx;
            t.pan = t.tilt = QLCChannel::invalid();
            for (quint32 ch = 0; ch < fxi->channels(); ch++)
            {
                const QLCChannel *qch = fxi->channel(ch);
                if (qch == nullptr)
                    continue;
                if (qch->preset() == QLCChannel::PositionPan)
                    t.pan = ch;
                else if (qch->preset() == QLCChannel::PositionPanFine)
                    t.panFine = ch;
                else if (qch->preset() == QLCChannel::PositionTilt)
                    t.tilt = ch;
                else if (qch->preset() == QLCChannel::PositionTiltFine)
                    t.tiltFine = ch;
                else if (qch->preset() == QLCChannel::SpeedPanTiltFastSlow || qch->preset() == QLCChannel::SpeedPanTiltSlowFast)
                {
                    t.speed = ch;
                    t.fast = qch->preset() == QLCChannel::SpeedPanTiltFastSlow ? 0 : 255;
                }
            }
            if (t.pan != QLCChannel::invalid() && t.tilt != QLCChannel::invalid())
                m_turns.append(t);
        }
    const double x = finger ? m_touch.x : m_ghost.x, y = finger ? m_touch.y : m_ghost.y;
    if (spot)
        m_follow.at(x, y, double(now));      // TRACK_APP_FOLLOW_R728
    else
        m_follow.off();
    // which of them: the nearest that can see the place; those that are on their way already have a start on the others
    QList<QPair<double, int> > close;
    for (int i = 0; spot && i < m_turns.count(); i++)
    {
        const Turn &t = m_turns.at(i);
        bool usable = trackAimSees(t.dmx, x, y) && e->r493DiscoHolds(t.fixture) == false
                   && ((m_ball.on || m_ball.homing) && m_ball.heads.contains(t.fixture)) == false;
        for (const Lamp &lamp : std::as_const(m_lamps))
            if (lamp.fixture == t.fixture && (lampOn(lamp) == false || full(lamp.group)))
                usable = false;
        if (usable)
            close << qMakePair(trackAimAway(t.dmx, x, y) - (t.on && t.hand != HandFollows ? 1.05 / TRACK_AIM_WIDE : 0.0)
                                + (t.ready == false || trackFollowEnds(t.panNow) ? FOLLOW_LATE / TRACK_AIM_WIDE : 0.0)
                                + (m_onTop && t.on == false ? FOLLOW_NEW / TRACK_AIM_WIDE : 0.0), i);        // (R728: those that are lit, and those that stand right)
    }
    std::sort(close.begin(), close.end());
    QSet<int> chosen;
    for (int k = 0; k < close.count() && k < CONTROL_HEADS; k++)
        if (k < 2 || close.at(k).first <= CONTROL_REACH)
            chosen.insert(close.at(k).second);
    aims2(now, &chosen);                     // TRACK_APP_CONTROL2_R713: LIFT, CROWD, a SPOT, a place that is played: the other heads
    aims3(&chosen);                          // TRACK_APP_HANDS_R714: page 3's plays, whatever stands under them
    countAims(&chosen);                      // TRACK_APP_MIDNIGHT_R717: all of them
    follows(now, finger ? m_touch.down : m_ghost.on, &chosen);       // TRACK_APP_FOLLOW_R728: the others, in the dark
    bool changed = false;
    for (int i = 0; i < m_turns.count(); i++)
    {
        Turn &t = m_turns[i];
        if (chosen.contains(i) == false)
        {
            if (t.on)
            {
                Function *f = e->m_doc->function(t.scene);
                if (f != nullptr)
                    f->unFlash(e->m_doc->masterTimer());
                t.on = false;
                t.homeMs = now;
                t.homeTill = now + 1600;
                t.homeLit = 0;
                t.shy = t.hand != HandNot && t.shine <= 0.0;         // TRACK_APP_FOLLOW_R728
                t.hand = HandNot;
                t.shine = t.drawn = 0.0;
                t.ready = false;
                changed = true;
            }
            // back at the engine's aim: how far is it? (its own value stands on the DMX a frame after ours is gone)
            if (t.homeMs >= 0 && now - t.homeMs >= 50)
            {
                double pan = 0.0, tilt = 0.0;
                qint64 way = 0;
                t.homeOff = 0.0;
                if (t.panNow >= 0.0 && standsAt(t, &pan, &tilt))
                {
                    t.homeOff = beamAngle(t.dmx, t.panNow, t.tiltNow, pan, tilt);
                    if (t.homeOff > (starts() ? 1.0 : 12.0))
                        way = qint64(1000.0 * qMax(qAbs(pan - t.panNow) / 65536.0 * TRACK_AIM_PAN / (t.shy ? FOLLOW_PAN : CONTROL_PAN_SPEED),
                                                   qAbs(tilt - t.tiltNow) / 65536.0 * TRACK_AIM_TILT / (t.shy ? FOLLOW_TILT : CONTROL_TILT_SPEED)));
                }
                t.homeFrom = t.homeMs;
                t.homeTill = t.homeMs + qMin(qint64(1600), way);
                if (starts())
                    homeDark(t, way);        // TRACK_APP_CONTROLSTART_R719
                t.homeMs = -1;
            }
            continue;
        }
        if (t.on == false)
        {
            Fixture *fxi = e->m_doc->fixture(t.fixture);
            if (fxi == nullptr || standsAt(t, &t.panNow, &t.tiltNow) == false)
                continue;
            bool fresh = false;
            Scene *aim = made(t.scene, QStringLiteral("TRACK R711: control aim %1").arg(t.dmx), &fresh);
            if (aim == nullptr)
                continue;
            t.scene = aim->id();
            aim->setBlendMode(Universe::ReplaceBlend);           // flashed: over the engine's aim, and over its figure (that is
                                                                 // relative, it would be added to an aim that only ran)
            aim->setValue(SceneValue(t.fixture, t.pan, uchar(int(t.panNow) >> 8)), true, false);
            aim->setValue(SceneValue(t.fixture, t.tilt, uchar(int(t.tiltNow) >> 8)), true, false);
            if (t.panFine != QLCChannel::invalid())
                aim->setValue(SceneValue(t.fixture, t.panFine, uchar(int(t.panNow) & 255)), true, false);
            if (t.tiltFine != QLCChannel::invalid())
                aim->setValue(SceneValue(t.fixture, t.tiltFine, uchar(int(t.tiltNow) & 255)), true, false);
            if (t.speed != QLCChannel::invalid())
                aim->setValue(SceneValue(t.fixture, t.speed, t.fast), true, false);
            aim->flash(e->m_doc->masterTimer(), true, true);
            t.on = true;
            t.homeMs = -1;
            t.homeTill = t.homeLit = 0;
            t.shine = t.drawn = 0.0;         // TRACK_APP_FOLLOW_R728
            t.ready = t.shy = false;
            t.sinceMs = now;
            changed = true;
        }
        int pan16 = 0, tilt16 = 0;
        if ((t.hand != HandNot ? followAim(i, t, x, y, &pan16, &tilt16) : aimNow(i, t, x, y, &pan16, &tilt16)) == false)
            continue;
        const bool dark = t.hand != HandNot && t.shine <= 0.0;       // TRACK_APP_FOLLOW_R728: all the motors have
        const double panMost = (dark ? FOLLOW_PAN : CONTROL_PAN_SPEED) / TRACK_AIM_PAN * 65536.0 * dt;
        const double tiltMost = (dark ? FOLLOW_TILT : CONTROL_TILT_SPEED) / TRACK_AIM_TILT * 65536.0 * dt;
        const double part = 1.0 - std::exp(-(t.hand != HandNot ? FOLLOW_QUICK : aimQuick(i)) * dt);     // it brakes into the spot
        t.panNow = qBound(0.0, t.panNow + qBound(-panMost, (pan16 - t.panNow) * part, panMost), 65535.0);
        t.tiltNow = qBound(0.0, t.tiltNow + qBound(-tiltMost, (tilt16 - t.tiltNow) * part, tiltMost), 65535.0);
        Scene *aim = qobject_cast<Scene *>(e->m_doc->function(t.scene));
        if (aim != nullptr)
        {
            aim->setValue(SceneValue(t.fixture, t.pan, uchar(int(t.panNow) >> 8)), false, false);
            aim->setValue(SceneValue(t.fixture, t.tilt, uchar(int(t.tiltNow) >> 8)), false, false);
            if (t.panFine != QLCChannel::invalid())
                aim->setValue(SceneValue(t.fixture, t.panFine, uchar(int(t.panNow) & 255)), false, false);
            if (t.tiltFine != QLCChannel::invalid())
                aim->setValue(SceneValue(t.fixture, t.tiltFine, uchar(int(t.tiltNow) & 255)), false, false);
        }
        t.there = swingLight(beamAngle(t.dmx, t.panNow, t.tiltNow, pan16, tilt16));
        if (t.hand != HandNot)
            followShine(t, x, y, dt);        // TRACK_APP_FOLLOW_R728
        else
            t.shine = t.drawn = 0.0;
    }
    if (changed)
        turnTell();
#else
    Q_UNUSED(now);
#endif
}

/* =====================================================================
 *  TRACK_APP_CONTROL_R712, the heads' zoom (r23/ZOOM.md; Tobias 12-25: "husk at moving heads har zoom, tænker ikke vi skal
 *  have noget kontrol til dem som sådan"). A hidden scene a head, flashed over the engine's zoom, its pulse and its trading
 *  heads, and given back with the aim. The engine's own pick (m_zoom), a saved look and all that is learned never see it
 * ===================================================================== */

bool TrackControl::full(const QString &group) const
{
    // FLASH, or his pad on RIG: full, nothing of ours on it. (Under BLACKOUT they are dark, and in nobody's way)
    return e->m_blackout == false && e->heldFull(group);
}

bool TrackControl::empty() const { return e->m_blackout && e->m_hitDark == false; }

int TrackControl::dmxNow(quint32 fixture, quint32 channel) const
{
    const Fixture *fxi = e->m_doc->fixture(fixture);
    int out = -1;
    const QList<Universe *> ua = e->m_doc->inputOutputMap()->claimUniverses();
    if (fxi != nullptr && fxi->universe() < quint32(ua.count()) && ua.at(int(fxi->universe())) != nullptr)
        out = int(ua.at(int(fxi->universe()))->preGMValue(int(fxi->address() + channel)));
    e->m_doc->inputOutputMap()->releaseUniverses(false);
    return out;
}

void TrackControl::zoomsMade()
{
    // prepare(): the scenes are there before his first touch - to look for one by its name among the show's functions takes a
    // moment that a finger would feel
#if CONTROL_AIMS
    if (m_zoomsRead)
        return;
    m_zoomsRead = true;
    for (const Lamp &p : std::as_const(m_lamps))
    {
        const Fixture *fxi = p.kind == Heads ? e->m_doc->fixture(p.fixture) : nullptr;
        for (quint32 ch = 0; fxi != nullptr && ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch == nullptr || (qch->preset() != QLCChannel::BeamZoomSmallBig && qch->preset() != QLCChannel::BeamZoomBigSmall))
                continue;
            Zoom z;
            z.fixture = p.fixture;
            z.channel = ch;
            z.dmx = p.dmx;
            z.group = p.group;
            z.turned = qch->preset() == QLCChannel::BeamZoomBigSmall;
            Scene *scene = made(z.scene, QStringLiteral("TRACK R712: control zoom %1").arg(z.dmx));
            if (scene != nullptr && scene->values().isEmpty())
                scene->setValue(SceneValue(z.fixture, z.channel, 0), true, false);       // (so that it is found again without a search)
            z.scene = scene != nullptr ? scene->id() : Function::invalidId();
            m_zooms.append(z);
            break;
        }
    }
#endif
}

qreal TrackControl::zoomTheirs(const Zoom &z) const
{
    // what the engine has this head's zoom at now, under ours. -1: it has none (a position or a programme of his own zooms)
    const Scene *scene = qobject_cast<const Scene *>(e->m_doc->function(e->m_active.value(QStringLiteral("zoom:") + z.group, Function::invalidId())));
    const QList<SceneValue> values = scene != nullptr ? scene->values() : QList<SceneValue>();
    for (const SceneValue &sv : values)
        if (sv.fxi == z.fixture && sv.channel == z.channel)
            return z.turned ? 255 - int(sv.value) : int(sv.value);
    return starts() ? zoomStart(z) : -1.0;       // TRACK_APP_CONTROLSTART_R719
}

TrackControl::Beam TrackControl::zoomWanted(const Zoom &z, qreal at) const
{
    // the beam, by what his hand does now
    Beam b;
#if CONTROL_AIMS
    if (e->r493DiscoHolds(z.fixture) || ((m_ball.on || m_ball.homing) && m_ball.heads.contains(z.fixture)))
        return b;                                // the ball's own
    qreal hangsX = 0.5, hangsY = 0.5, rowY = 0.5;
    for (const Lamp &p : m_lamps)
        if (p.fixture == z.fixture)
        {
            if (lampOn(p) == false || full(p.group))
                return b;                        // off, or full: nothing of ours on it
            hangsX = p.x;
            hangsY = p.y;
            rowY = p.rowY;
        }
    for (int i = 0; i < m_turns.count(); i++)
    {
        const Turn &t = m_turns.at(i);
        if (t.fixture != z.fixture || t.on == false)
            continue;
        if (zoom2(z, i, &b))
            return b;                            // TRACK_APP_CONTROL2_R713: an aim of its own: LIFT, CROWD, a SPOT, a place
        // at his finger, or where AGAIN goes with it: one pool, the same size wherever it is, that opens as it runs
        const qreal x = m_touch.on ? m_touch.x : m_ghost.x, y = m_touch.on ? m_touch.y : m_ghost.y;
        b.zoom = trackBeamFor(trackAimAway(t.dmx, x, y), trackAimHigh(t.dmx), TRACK_BEAM_SPOT * (1.0 + (TRACK_BEAM_OPENS - 1.0) * m_poolOpen));
        return b;
    }
    if (m_topNow >= 1.0 && m_dark.on == false && m_wind.on == false && m_land.on == false && e->m_blackout == false && counted() == false)
        return b;                                // TRACK_APP_ONTOP_R717: a head he does not turn has the room's own beam: it plays on
    if (zoom2(z, -1, &b))
        return b;                                // TRACK_APP_CONTROL2_R713: CROWD, ROOF, his line
    if (m_dark.on && starts())
        return b;                                // TRACK_APP_CONTROLSTART_R719: the 1 brings the start scene back, as it stands
    if (m_dark.on)
    {
        b.zoom = 255.0;                          // it opens while nobody sees it: the 1 comes with the whole room
        b.way = BeamNow;
        return b;
    }
    if (m_wind.on)
    {
        b.zoom = z.from * (1.0 - qBound(0.0, (at - m_wind.at) / m_wind.beats, 1.0));      // it closes as the wall comes in
        b.way = BeamEven;
        return b;
    }
    for (const Wave &w : m_waves)
    {
        // a throw: open before its light gets there, and until it has gone out on this head (compose(), the waves)
        const qreal along = (hangsX - w.x) * roomShape * w.dx + (hangsY - w.y) * w.dy;
        if (at < w.at || along < -0.07 || at - w.at - qBound(0.0, along / w.len, 1.0) * w.beats > 0.8 * w.beats)
            continue;
        b.zoom = 255.0;
        b.way = BeamNow;
        return b;
    }
    if (m_land.on)
    {
        // the landing: everything wide on its first beat, then evenly to where the engine has it, as its light falls
        const qreal x = at - m_land.at - (m_land.out ? rowY * 0.95 : 0.0), theirs = e->m_blackout ? 255.0 : zoomTheirs(z);
        if (x < 1.0 || theirs >= 0.0)
        {
            const qreal s = qBound(0.0, (x - 1.0) / 2.5, 1.0);
            b.zoom = 255.0 + (qMax(0.0, theirs) - 255.0) * s;
            b.way = x < 1.0 ? BeamNow : BeamEven;
            return b;
        }
    }
    if (e->m_blackout)
    {
        // his hits in the empty room: the beam the engine had when the room went, as long as the section lasts (or his loop)
        b.zoom = z.was >= 0.0 && (m_wasSection == m_section || m_loopL > 0) ? z.was : quiet() ? CONTROL_BLACK_WIDE : CONTROL_BLACK_MID;
        b.way = z.on ? BeamEven : BeamNow;
    }
#else
    Q_UNUSED(z);
    Q_UNUSED(at);
#endif
    return b;
}

void TrackControl::pool(qint64 now, qreal dt)
{
    // how fast his finger runs over the floor, or AGAIN's with it (room widths a second), and how far the pool has opened. A
    // finger says where it is now and then, not every frame: the way it went over the time that took
#if CONTROL_AIMS
    if (m_touch.on || m_ghost.on)
    {
        const qreal x = m_touch.on ? m_touch.x : m_ghost.x, y = m_touch.on ? m_touch.y : m_ghost.y;
        if (m_poolX < 0.0)
        {
            m_poolSpeed = 0.0;
            m_poolMs = now;
        }
        else if (x != m_poolX || y != m_poolY)
        {
            m_poolSpeed = std::hypot(x - m_poolX, (y - m_poolY) / roomShape) * 1000.0 / qMax(qint64(10), now - m_poolMs);
            m_poolMs = now;
        }
        else if (now - m_poolMs > 120)
            m_poolSpeed = 0.0;
        m_poolX = x;
        m_poolY = y;
        m_poolRun += (m_poolSpeed - m_poolRun) * qMin(1.0, 8.0 * dt);
        m_poolOpen = trackBeamOpen(m_poolOpen, m_poolRun, dt, beatMs() / 1000.0);
        return;
    }
#else
    Q_UNUSED(now);
    Q_UNUSED(dt);
#endif
    m_poolX = -1.0;
    m_poolSpeed = m_poolRun = m_poolOpen = 0.0;
}

void TrackControl::zooms(qint64 now)
{
#if CONTROL_AIMS
    const qreal dt = m_zoomMs < 0 ? 0.01 : qBound(0.0, qreal(now - m_zoomMs) / 1000.0, 0.1), at = played(now);
    m_zoomMs = now;
    pool(now, dt);
    for (Zoom &z : m_zooms)
    {
        if (m_wind.on && z.windAt != m_wind.at)
        {
            const int stands = z.on ? -1 : dmxNow(z.fixture, z.channel);
            z.windAt = m_wind.at;
            z.from = qMax(CONTROL_WIND_LEAST, z.on || stands < 0 ? z.now : qreal(z.turned ? 255 - stands : stands));
        }
        Beam b = zoomWanted(z, at);
        if (b.zoom < 0.0)
        {
            if (z.on == false)
                continue;
            // given back: with an aim that goes home at once, its light is low; else it closes to the engine's own first, within a beat
            const Turn *t = turnOf(z.fixture);
            const qreal theirs = zoomTheirs(z);
            if (z.freeMs < 0)
                z.freeMs = now;
            if (theirs < 0.0 || qAbs(theirs - z.now) <= TRACK_BEAM_SLACK || qreal(now - z.freeMs) >= beatMs()
                || (t != nullptr && (t->homeMs >= 0 || now < t->homeTill)))
            {
                Function *f = e->m_doc->function(z.scene);
                if (f != nullptr)
                    f->unFlash(e->m_doc->masterTimer());
                z.on = z.moves = false;
                z.freeMs = -1;
                continue;
            }
            b.zoom = theirs;
            b.way = BeamEven;
        }
        else
            z.freeMs = -1;
        Scene *scene = nullptr;
        if (z.on == false)
        {
            const int stands = dmxNow(z.fixture, z.channel);
            scene = made(z.scene, QStringLiteral("TRACK R712: control zoom %1").arg(z.dmx));
            if (scene == nullptr || stands < 0)
                continue;
            z.scene = scene->id();
            z.now = b.way == BeamNow || e->m_blackout ? b.zoom : qreal(z.turned ? 255 - stands : stands);        // (under BLACKOUT it stands at nought)
            z.moves = false;
            scene->setBlendMode(Universe::ReplaceBlend);         // over the engine's zoom, and over its pulse
            scene->setValue(SceneValue(z.fixture, z.channel, uchar(qBound(0, qRound(z.turned ? 255.0 - z.now : z.now), 255))), true, false);
            scene->flash(e->m_doc->masterTimer(), true, true);
            z.on = true;
            continue;
        }
        const int was = qRound(z.now);
        const qreal most = TRACK_BEAM_PACE * dt;
        z.now = b.way == BeamNow ? b.zoom : b.way == BeamEven ? z.now + qBound(-most, b.zoom - z.now, most)
                                                             : trackBeamStep(z.now, b.zoom, dt, &z.moves);
        if (qRound(z.now) == was)
            continue;
        scene = qobject_cast<Scene *>(e->m_doc->function(z.scene));
        if (scene != nullptr)
            scene->setValue(SceneValue(z.fixture, z.channel, uchar(qBound(0, qRound(z.turned ? 255.0 - z.now : z.now), 255))), false, false);
    }
#else
    Q_UNUSED(now);
#endif
}

void TrackControl::zoomsOff()
{
    // letGo(): the DMX is the engine's own again
    for (Zoom &z : m_zooms)
    {
        Function *f = z.on && e->m_doc != nullptr ? e->m_doc->function(z.scene) : nullptr;
        if (f != nullptr)
            f->unFlash(e->m_doc->masterTimer());
        z.on = z.moves = false;
        z.freeMs = -1;
        z.windAt = -1.0;
    }
    m_zoomMs = -1;
    m_poolX = -1.0;
    m_poolSpeed = m_poolRun = m_poolOpen = 0.0;
}

bool TrackControl::zoomsOn(qint64 now) const
{
    // on their way back to the engine's. Under BLACKOUT it has none, and its mask would send them to nought between two hits of
    // his: there they stay for his next one, as long as the animation laser's picture does
    if (e->m_blackout && qreal(now - m_litMs) > CONTROL_KEEP * qMax(200.0, beatMs()))
        return false;
    return std::any_of(m_zooms.constBegin(), m_zooms.constEnd(), [](const Zoom &z) { return z.on; });
}

qreal TrackControl::poolNow() const
{
    // how big the light at his finger is on the floor: the ring his page draws round it
#if CONTROL_AIMS
    const qreal x = m_touch.on ? m_touch.x : m_ghost.x, y = m_touch.on ? m_touch.y : m_ghost.y;
    qreal sum = 0.0;
    int n = 0;
    for (const Turn &t : m_turns)
        for (const Zoom &z : m_zooms)
            if (t.on && z.fixture == t.fixture && z.on && m_atFinger.contains(t.fixture))          // (R713: a SPOT's heads are not at it)
            {
                sum += trackBeamWidth(trackAimAway(t.dmx, x, y), trackAimHigh(t.dmx), z.now);
                n++;
            }
    return (n > 0 ? sum / n : TRACK_BEAM_SPOT) / TRACK_BEAM_ROOM;
#else
    return 0.12;
#endif
}

void TrackControl::turnsOff(bool soft)
{
    // SHOW OFF, another track, ENERGY 0: the aims are the engine's again
    bool changed = false;
    for (Turn &t : m_turns)
    {
        Function *f = t.on && e->m_doc != nullptr ? e->m_doc->function(t.scene) : nullptr;
        if (f != nullptr)
            f->unFlash(e->m_doc->masterTimer());
        changed = changed || t.on;
        t.on = false;
        t.homeMs = -1;
        t.homeTill = t.homeLit = 0;
        t.hand = HandNot;                    // TRACK_APP_FOLLOW_R728
        t.shine = t.drawn = 0.0;
        t.ready = t.shy = false;
    }
    m_follow.off();
    if (soft == false)
        m_turns.clear();
    m_turnMs = -1;
    if (changed)
        turnTell();
}

/* =====================================================================
 *  WIND UP: in towards the DJ as long as it is held; out on the 1, or on the drop by itself
 * ===================================================================== */

void TrackControl::wind(bool down, bool button)
{
    const qint64 now = e->m_clock.elapsed();
    if (down == false)
    {
        if (lifted(FingerWind, button) && m_wind.on && m_wind.held)
        {
            m_wind.held = false;
            m_wind.let = played(now);
            tell(false);
        }
        return;
    }
    const bool fresh = pressed(FingerWind, button);
    if (m_wind.on)
    {
        if (m_wind.held == false)            // the finger is back before the 1: it goes on
        {
            m_wind.held = true;
            m_wind.let = -1.0;
            tell(false);
        }
        return;
    }
    if (fresh == false || ready() == false || stalled(now))
        return;
    wake();
    const qreal in = within(now);
    const qreal left = qreal(m_toNext) - in;
    m_wind.drop = m_next == QLatin1String("drop") && m_toNext > 0 && left <= 36.0;
    if (m_wind.drop)
        m_wind.beats = qMax(0.25, left);
    else
    {
        m_wind.beats = 4.0 - m_inBar - in;
        while (m_wind.beats < 12.5)
            m_wind.beats += 4.0;
    }
    m_wind.on = m_wind.held = true;
    m_wind.build = m_state == QLatin1String("build");
    m_wind.at = played(now);
    m_wind.let = -1.0;
    m_land.on = false;
    frame();
    log(QStringLiteral("wind:%1").arg(m_wind.drop ? QStringLiteral("drop") : QStringLiteral("1")));
    tell(false);
}

qreal TrackControl::windPos() const
{
    return m_wind.on ? qBound(0.0, (played(e->m_clock.elapsed()) - m_wind.at) / m_wind.beats, 1.0) : 0.0;
}

QString TrackControl::windTo() const
{
    return m_wind.on == false ? QString() : m_wind.drop && m_wind.held ? QStringLiteral("drop") : QStringLiteral("1");
}

int TrackControl::windBeats() const
{
    if (m_wind.on == false)
        return 0;
    const qint64 now = e->m_clock.elapsed();
    qreal left = m_wind.at + m_wind.beats - played(now);
    if (m_wind.held == false)
    {
        qreal one = 4.0 - m_inBar - within(now);
        if (played(now) - m_wind.let + one < 0.3)
            one += 4.0;
        left = left > 0.0 ? qMin(left, one) : one;
    }
    return qMax(1, int(std::ceil(left - 0.001)));
}

/* =====================================================================
 *  BALL: the heads that reach the ball go dark and turn to it; on the 1 the room falls away and only the ball is lit
 * ===================================================================== */

bool TrackControl::ballBuild()
{
    const QList<quint32> heads = e->roomDiscoHeads();
    QString group;
    for (const Lamp &lamp : std::as_const(m_lamps))
        if (lamp.kind == Heads && heads.contains(lamp.fixture) && lampOn(lamp))
            group = lamp.group;
    if (group.isEmpty())
        return false;
    for (quint32 f : heads)
        if (e->m_groups[group].fixtures.contains(f) == false)
            return false;
    // the engine's own ball knows the aims, the zoom and the colour (r493DiscoBuild): its two scenes, copied - so that
    // its moment and his can never pull the same scene from each other
    if (e->m_r493DiscoPhase == 0 && e->r493DiscoBuild(group, heads) == false)
        return false;
    const Scene *look = qobject_cast<Scene *>(e->m_doc->function(e->m_r493DiscoLook));
    const Scene *gone = qobject_cast<Scene *>(e->m_doc->function(e->m_r493DiscoDark));
    if (look == nullptr || gone == nullptr || look->values().isEmpty() || gone->values().isEmpty())
        return false;
    Scene *mine = e->r497BloomScene(m_ball.look, QStringLiteral("TRACK R711: control ball"));
    Scene *mineDark = e->r497BloomScene(m_ball.darkId, QStringLiteral("TRACK R711: control ball dark"));
    if (mine == nullptr || mineDark == nullptr)
        return false;
    const QList<SceneValue> a = look->values(), b = gone->values();
    for (const SceneValue &sv : a)
        mine->setValue(sv);
    for (const SceneValue &sv : b)
        mineDark->setValue(sv);
    mine->setBlendMode(Universe::ReplaceBlend);
    mineDark->setBlendMode(Universe::ReplaceBlend);
    m_ball.look = mine->id();
    m_ball.darkId = mineDark->id();
    m_ball.heads = heads;
    m_ball.group = group;
    // TRACK_APP_WHITE_R718: the heads' colour channels as the room has them (one the look does not write stands at nought)
    m_ballWhite = false;
    m_ballOwn.clear();
    for (quint32 f : heads)
    {
        const Fixture *fxi = e->m_doc->fixture(f);
        const quint32 dimmer = fxi != nullptr ? e->dimmerChannel(e->m_doc->fixture(f)) : QLCChannel::invalid();
        for (quint32 ch = 0; fxi != nullptr && ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch != nullptr && ch != dimmer && (qch->group() == QLCChannel::Colour || (qch->group() == QLCChannel::Intensity && qch->colour() != QLCChannel::NoColour)))
                m_ballOwn.append(SceneValue(f, ch, mine->value(f, ch)));
        }
    }
    return true;
}

void TrackControl::ball()
{
    const qreal at = played(e->m_clock.elapsed());
    if (m_ball.on)
    {
        if (m_ball.lit && m_ball.leaving == false && stalled(e->m_clock.elapsed()) == false)
            m_ball.leaving = true;           // the room is back on the 1
        else
            ballOff(true);
        m_ball.since = at;
        log(QStringLiteral("ball-off"));
        tell(false);
        return;
    }
    if (ready() == false || stalled(e->m_clock.elapsed()))
        return;
    wake();
    if (m_ball.homing)
    {
        Function *old = e->m_doc->function(m_ball.darkId);
        if (old != nullptr)
            old->unFlash(e->m_doc->masterTimer());
        m_ball.homing = false;
    }
    if (ballBuild() == false)
        return;
    m_ball.on = true;
    turnTell();
    m_ball.lit = m_ball.leaving = false;
    m_ball.at = m_ball.since = at;
    // dark first, then the aim: it reaches the motors with the light off
    Function *look = e->m_doc->function(m_ball.look);
    look->requestAttributeOverride(CONTROL_INTENSITY, 0.0);
    look->flash(e->m_doc->masterTimer(), true, true);
    frame();
    log(QStringLiteral("ball"));
    tell(false);
}

void TrackControl::ballOff(bool now)
{
    Q_UNUSED(now);
    if (m_ball.on == false)
        return;
    // the light goes, the aim is given back, and the heads travel home in the dark
    Function *look = e->m_doc != nullptr ? e->m_doc->function(m_ball.look) : nullptr;
    Function *gone = e->m_doc != nullptr ? e->m_doc->function(m_ball.darkId) : nullptr;
    if (gone != nullptr)
        gone->flash(e->m_doc->masterTimer(), true, true);
    if (look != nullptr)
        look->unFlash(e->m_doc->masterTimer());
    m_ball.on = m_ball.lit = m_ball.leaving = false;
    m_ball.homing = gone != nullptr;
    m_ball.home = qreal(e->m_clock.elapsed());
    turnTell();
}

/* =====================================================================
 *  WAIT FOR: he sets colour, heads, bars, laser, speed and ENERGY in peace; it all falls on the next section's first beat
 *  (or, ON THE 1, on the next 1). The tiles make their own calls (toggleColourOverride() ...): each of them asks caught()
 *  first, and what the tiles read shows what waits. When it falls the same calls are made for real - what landed is his,
 *  exactly as if he had tapped it there
 * ===================================================================== */

void TrackControl::wait()
{
    if (m_wait.on)
    {
        if (waitKeys().isEmpty())
            waitClear();
        return;
    }
    if (ready() == false || m_next.isEmpty() || starts())        // (TRACK_APP_CONTROLSTART_R719: it is for the engine's next look)
        return;
    m_wait.one = false;
    m_wait.due = -1;
    m_wait.section = m_section;
    m_wait.state = m_state;
    m_wait.colours = e->m_startColour ? QStringList() : e->m_overrideSet;
    m_wait.mode = e->m_colourMode;
    m_wait.speed = e->m_speed;
    m_wait.heads = e->m_positionMode;
    m_wait.barsAim = e->m_r552Aim;
    m_wait.barsOn = e->m_r552On;
    m_wait.barsChase = e->m_r552On && e->m_r552Chase;
    m_wait.laserOn = e->m_r561On;
    m_wait.laser = e->r561Picked() ? e->r561IndexNow(e->r561Figures()) : -1;
    m_wait.laserName = m_wait.laser >= 0 ? e->aniProgram() : QString();
    m_wait.energy = m_wait.energyAuto = -1;
    m_wait.on = true;
    log(QStringLiteral("wait:") + m_next);
    waitTell();
}

QStringList TrackControl::waitKeys() const
{
    QStringList out;
    if (m_wait.on == false)
        return out;
    if (m_wait.colours != e->m_overrideSet)
        out << QStringLiteral("colour");
    if (m_wait.mode != e->m_colourMode)
        out << QStringLiteral("mode");
    if (m_wait.speed != e->m_speed)
        out << QStringLiteral("speed");
    if (m_wait.heads != e->m_positionMode)
        out << QStringLiteral("heads");
    if (m_wait.barsAim != e->m_r552Aim || m_wait.barsOn != e->m_r552On || m_wait.barsChase != (e->m_r552On && e->m_r552Chase))
        out << QStringLiteral("bars");
    if (m_wait.laserOn != e->m_r561On || m_wait.laser != (e->r561Picked() ? e->r561IndexNow(e->r561Figures()) : -1))
        out << QStringLiteral("laser");
    if (m_wait.energy >= 0 || (m_wait.energyAuto >= 0 && (m_wait.energyAuto == 1) != e->m_roomAuto))
        out << QStringLiteral("energy");
    return out;
}

void TrackControl::waitTell()
{
    // the tiles read what waits: every property they stand on has a new value
    emit e->liveChanged();
    emit e->barsHandChanged();
    emit e->aniHandChanged();
    emit e->controlEnergyShown();
    tell(false);
}

void TrackControl::waitNow()
{
    if (m_wait.on == false || waitKeys().isEmpty())
        return;
    m_wait.one = m_wait.one == false;
    tell(false);
}

void TrackControl::waitClear(bool tellIt)
{
    if (m_wait.on == false)
        return;
    m_wait.on = m_wait.one = false;
    m_wait.due = -1;
    if (tellIt)
        log(QStringLiteral("wait-clear"));
    waitTell();
}

bool TrackControl::caughtEnergy(int percent, int live)
{
    if (m_wait.on == false || m_inBeat || m_landing || ready() == false)
        return false;
    m_wait.energy = percent == live && e->m_roomAuto == false ? -1 : qBound(0, percent, 100);
    m_wait.energyAuto = e->m_roomAuto ? 0 : -1;          // a hand on it takes it off the clock
    waitTell();
    return true;
}

bool TrackControl::caught(const QString &call, const QString &text, int number)
{
    if (m_wait.on == false || m_inBeat || m_landing || ready() == false)
        return false;
    auto usable = [this](const QString &c) { return TrackEngine::r711Banned(c) == false && e->m_palette.contains(c); };
    auto secondFor = [this, usable](const QString &lead, const QString &never) {
        // the second colour he has not picked himself: one that goes with the first (as accentFor(), but without a throw of
        // the engine's dice - nothing at all may change until it falls)
        QStringList fits, others;
        const QStringList pairs = lead == QLatin1String("white") ? QStringList() : TrackEngine::r711Pairs(lead);
        for (const QString &p : std::as_const(e->m_palette))
            if (p != lead && p != never && p != QLatin1String("white") && usable(p))
                (pairs.contains(p) ? fits : others) << p;
        return fits.isEmpty() == false ? fits.at(m_beats % int(fits.count())) : others.value(0);
    };
    if (call == QLatin1String("colour"))                 // AUTO, or the one colour
    {
        m_wait.colours = usable(text) ? QStringList(text) : QStringList();
        m_wait.mode = 0;
    }
    else if (call == QLatin1String("tile"))              // as toggleColourOverride()
    {
        if (text.isEmpty())
            return true;
        QStringList set = m_wait.colours;
        if (usable(text) == false)
        {
            emit e->colourRejected(text);
            return true;
        }
        if (set.contains(text))
            set.removeAll(text);
        else
            set.append(text);
        if (m_wait.mode != 0 && set.count() < 2)
        {
            const QString second = set.isEmpty() ? QString() : secondFor(set.first(), text);
            if (second.isEmpty())
            {
                emit e->colourRejected(text);
                return true;
            }
            set.append(second);
        }
        m_wait.colours = set;
    }
    else if (call == QLatin1String("mode"))              // as setColourMode(): FADE and CHASE need two
    {
        number = qBound(0, number, 2);
        if (number != 0 && m_wait.colours.count() < 2)
        {
            QString lead = m_wait.colours.isEmpty() ? e->m_colour : m_wait.colours.first();
            if (lead.isEmpty() || lead == QLatin1String("white") || usable(lead) == false)
                lead = e->firstRoomColour();
            const QString second = lead.isEmpty() ? QString() : secondFor(lead, QString());
            if (second.isEmpty())
                return true;
            m_wait.colours = QStringList() << lead << second;
        }
        m_wait.mode = number;
    }
    else if (call == QLatin1String("speed"))
        m_wait.speed = qBound(-2, number, 1);
    else if (call == QLatin1String("heads"))
    {
        if (text.isEmpty() || text == QLatin1String("start") || text == QLatin1String("column") || text == QLatin1String("down"))
            m_wait.heads = text;
    }
    else if (call == QLatin1String("barsAim"))
    {
        if (text.isEmpty() || text == QLatin1String("home") || text == QLatin1String("under") || text == QLatin1String("down"))
            m_wait.barsAim = text;
    }
    else if (call == QLatin1String("barsOn"))
    {
        m_wait.barsOn = number != 0;
        m_wait.barsChase = m_wait.barsChase && m_wait.barsOn;
    }
    else if (call == QLatin1String("barsChase"))
    {
        m_wait.barsChase = number != 0;
        m_wait.barsOn = m_wait.barsOn || m_wait.barsChase;
    }
    else if (call == QLatin1String("barsAuto"))
    {
        m_wait.barsAim.clear();
        m_wait.barsOn = m_wait.barsChase = false;
    }
    else if (call == QLatin1String("laserOn"))
        m_wait.laserOn = number != 0;
    else if (call == QLatin1String("laserAuto"))
    {
        m_wait.laserOn = false;
        m_wait.laser = -1;
    }
    else if (call == QLatin1String("laser") || call == QLatin1String("laserStep"))
    {
        const QList<QPair<QString, quint32> > menu = e->r561Figures();
        const int n = int(menu.count());
        if (call == QLatin1String("laserStep") && number != 0 && n > 0)
        {
            const int at = m_wait.laser >= 0 ? m_wait.laser : e->r561IndexNow(menu);
            number = at < 0 ? (number > 0 ? 0 : n - 1) : (at + (number > 0 ? 1 : -1) + n) % n;
        }
        else if (call == QLatin1String("laserStep"))
            number = -1;
        m_wait.laser = number >= 0 && number < n ? number : -1;
        m_wait.laserName = m_wait.laser >= 0 ? e->aniMenu().value(m_wait.laser).toMap().value(QStringLiteral("name")).toString() : QString();
    }
    else if (call == QLatin1String("energyAuto"))
    {
        m_wait.energyAuto = (number != 0) == e->m_roomAuto ? -1 : number != 0 ? 1 : 0;
        if (number != 0)
            m_wait.energy = -1;
    }
    else
        return false;
    if (waitKeys().isEmpty())
        m_wait.one = false;
    waitTell();
    return true;
}

bool TrackControl::due(const QString &state, int beat, int secStart, int *percent, bool *automatic)
{
    m_wait.due = -1;
    if (m_wait.on == false)
        return false;
    // the next section: a later one than the one he opened it in, or the kind it waits for (the DJ's jump back is neither)
    const bool turned = m_section >= 0 && (state != m_state || qAbs(secStart - m_section) > 8);
    const bool next = turned && (secStart > m_wait.section || state != m_wait.state);
    const bool one = m_wait.one && (beat - secStart) % 4 == 0;
    if (next == false && one == false)
        return false;
    m_wait.due = beat;
    if (m_wait.energy < 0 && m_wait.energyAuto < 0)
        return false;
    *percent = m_wait.energy;
    *automatic = m_wait.energyAuto == 1;
    m_wait.energy = m_wait.energyAuto = -1;
    m_landing = true;                    // (the manager sets it now; waitLand() closes)
    m_wait.fell = true;
    return true;
}

void TrackControl::waitLand()
{
    const QStringList keys = waitKeys();
    const int count = int(keys.count()) + (m_wait.fell ? 1 : 0);
    const auto w = m_wait;
    m_wait.on = m_wait.one = m_wait.fell = false;
    m_wait.due = -1;
    m_landing = true;
    if (keys.contains(QLatin1String("colour")))
    {
        // the tiles as he would tap them: the old ones off, the new ones on in his order
        if (w.colours.isEmpty() || e->m_overrideSet.isEmpty() == false)
            e->setColourOverride(QString());
        for (const QString &c : w.colours)
            e->toggleColourOverride(c);
    }
    if (w.mode != e->m_colourMode && (w.mode != 0 || e->m_overrideSet.isEmpty() == false))
        e->setColourMode(w.mode);
    if (keys.contains(QLatin1String("speed")))
        e->setSpeed(w.speed);
    if (keys.contains(QLatin1String("heads")))
        e->setPositionMode(w.heads);
    if (keys.contains(QLatin1String("bars")))
    {
        if (w.barsOn == false && w.barsAim.isEmpty())
            e->barsAuto();
        else
        {
            e->setBarsAim(w.barsAim);
            e->setBarsOn(w.barsOn);
            e->setBarsChase(w.barsChase);
        }
    }
    if (keys.contains(QLatin1String("laser")))
    {
        if (w.laserOn == false && w.laser < 0)
            e->aniAuto();
        else
        {
            // ON first: the picture he chose plays now, in the section it landed on
            const bool on = e->m_r561On;
            if (w.laser >= 0 && w.laserOn == false && on == false)
                e->setAniOn(true);
            else
                e->setAniOn(w.laserOn);
            e->aniPick(w.laser);
            if (w.laser >= 0 && w.laserOn == false && on == false)
                e->setAniOn(false);
        }
    }
    m_landing = false;
    m_logs << (QStringLiteral("wait-land:%1").arg(count > 0 ? keys.join(QLatin1Char('+')) + (w.fell ? QStringLiteral("+energy") : QString()) : QStringLiteral("nothing")));
    waitTell();
    emit e->controlLanded(count);
}

/* =====================================================================
 *  The engine's side
 * ===================================================================== */

bool TrackControl::fresh(qreal since) const
{
    const qreal ago = played(e->m_clock.elapsed()) - since;
    return ago >= -0.5 && ago <= 4.3;
}

void TrackControl::top(const QString &state, int beat, int secStart, const QString &nextState, int beatsToNext)
{
    const int from = e->m_realSecStart > 0 ? e->m_realSecStart : secStart;
    const bool moved = state == m_state && qAbs(from - m_section) <= 8 && from <= beat;      // the flag itself was moved
    const bool turned = m_section >= 0 && (state != m_state || (from != m_section && moved == false));
    m_beat = beat;
    m_state = state;
    m_next = nextState;
    m_toNext = beatsToNext;
    m_section = from;
    for (QHash<QString, Mirrors>::iterator it = m_mirrors.begin(); it != m_mirrors.end(); ++it)
        if (e->m_position.contains(it.key()) == false)
            it.value().lost = true;          // SHOW ON, a stop: the engine does not know where they stand
    if (m_wait.on && ready() == false && e->m_lastState.isEmpty() == false)
        waitClear();
    if (m_wait.on && m_wait.due == beat)
        waitLand();
    else
        m_landing = false;
    top2(turned);                            // TRACK_APP_CONTROL2_R713
    pullTop(turned);                         // TRACK_APP_NEXT_R714
    top3(turned);                            // TRACK_APP_HANDS_R714
    countTop(turned);                        // TRACK_APP_MIDNIGHT_R717
    if (turned == false)
        return;
    // a new section: the loop and the ball are over, WIND UP lets go on the drop it was wound up to
    m_secBar = -1;                           // (set when the beat is drawn)
    // (TRACK_APP_CONTROL_R712: not under BLACKOUT: there is no look of the room's to go back to, it would end in pitch black on the
    // drop. The loop counts from the new section's first beat then)
    if (m_loopL > 0 && empty() == false && fresh(m_loopSince) == false)
    {
        m_loopL = m_candL = 0;
        m_loop.clear();
        m_cand.clear();
        m_heard.clear();
        m_loopKinds.clear();
        m_ghost.on = false;
        m_logs << QStringLiteral("again-end:section");
    }
    if (m_ball.on && empty() == false && (m_ball.leaving || fresh(m_ball.at) == false))
    {
        ballOff(true);
        m_logs << QStringLiteral("ball-end:section");
    }
    if (m_wind.on && state == QLatin1String("drop"))
        m_wind.let = -2.0;
}

void TrackControl::drawn(int beatInBar)
{
    for (const QString &what : std::as_const(m_logs))
        log(what);                           // (written on the beat it fell on)
    m_logs.clear();
    m_beats++;
    if (starts() == false)                   // TRACK_APP_CONTROLSTART_R719: over the start scene startBeat() has set the clock
    {
        m_startMs = e->m_beatStartMs;
        m_ownMs = 0.0;
        m_crossMs = -1;
    }
    m_hueMs = -1000;                         // the beat may have brought another colour
    if (beatInBar <= m_inBar)
        m_bar++;
    m_inBar = beatInBar;
    if (m_secBar < 0)
        m_secBar = m_bar;
    beat2(beatInBar);                        // TRACK_APP_CONTROL2_R713
    pullBeat();                              // TRACK_APP_NEXT_R714
    beat3();                                 // TRACK_APP_HANDS_R714
    countBeat(beatInBar);                    // TRACK_APP_MIDNIGHT_R717
    if (m_awake == false)
    {
        m_ran = 4.0 * m_bar + m_inBar;
        if (m_candL > 0 && m_beats - m_candAt > 10.0)
        {
            m_candL = 0;
            m_cand.clear();
        }
        tell(false);
        return;
    }
    const qreal at = m_beats, here = 4.0 * m_bar + m_inBar;
    const bool one = beatInBar == 0;
    const QList<int> kinds = m_held.keys();
    for (int kind : kinds)
        if (at - m_held.value(kind).since >= 0.55)
        {
            m_tapGap = 0.0;
            hit(kind, at, false);            // held: it goes on by itself, one hit a beat
        }
    if (here <= m_ran)
        m_ran = here - 0.001;                // the DJ's loop, or a jump inside the bar: the bar grid goes on from here
    loopRun(m_ran, here);
    m_ran = here;
    if (m_candL > 0 && m_loopL <= 0 && at - m_candAt > 10.0)
    {
        m_candL = 0;
        m_cand.clear();
    }
    if (darkLands(one, m_secBar == m_bar, at))
    {
        m_dark.on = m_dark.held = m_dark.drop = false;
        m_dark.to = -1.0;
        land(false);
    }
    const int wound = windLands(one, at);
    if (wound > 0)
    {
        m_wind.on = m_wind.held = false;
        land(wound == 1);                    // a drop: the whole room on the kick. A 1: out from the DJ
    }
    if (m_land.on && at - m_land.at > 4.0)
        m_land.on = false;
    if (m_ball.on)
    {
        const qreal need = qMax(3.1, 1600.0 / qMax(200.0, beatMs()));
        if (m_ball.lit == false && (one || at - m_ball.at > need + CONTROL_LONGEST) && at - m_ball.at >= need)
            m_ball.lit = true;
        else if (m_ball.leaving && ((one && at - m_ball.since >= 0.25) || at - m_ball.since > CONTROL_LONGEST))
            ballOff(false);
    }
    // the engine has the room again
    if (isDrop(m_state) && m_beat == m_section && starts() == false)
        m_backBeat = m_backOne = m_backAt = -1.0;                // a drop never waits for the taps before it
    if (m_backBeat >= 0.0 && at - m_backBeat >= qMax(0.6, m_backWait))
        m_backBeat = -1.0;
    if (m_backOne >= 0.0 && ((one && at - m_backOne >= m_backLeast) || at - m_backOne > CONTROL_LONGEST))
        m_backOne = -1.0;
    if (m_backAt >= 0.0 && at >= m_backAt - 0.01)
        m_backAt = -1.0;
    if ((one && at - m_restAt >= 0.25) || at - m_restAt > CONTROL_LONGEST)
        m_restKinds.clear();
    if (m_touch.on && m_touch.down == false && ((one && at - m_touch.up >= 0.25) || at - m_touch.up > CONTROL_LONGEST))
        m_touch.on = false;
    if (resting() == false)
    {
        // short hits are over; a break's long swell rings on under the engine's light (never both laser types)
        for (int i = int(m_hits.count()) - 1; i >= 0; i--)
        {
            const Hit &h = m_hits.at(i);
            const bool other = (h.kind == Laser && onStage(Bars)) || (h.kind == Bars && onStage(Laser)) || h.kind >= PlaceBack;
            // (TRACK_APP_CONTROL_R712: under BLACKOUT there is no engine's light to ring on under: black on this beat, as the room
            // would have been back on it)
            if (h.at < at - 0.3 && m_loopL <= 0 && (h.longOne == false || other || (e->m_blackout && h.at <= at - CONTROL_RING)))
                m_hits.removeAt(i);
        }
    }
    frame();
    tell(false);
}

void TrackControl::stop(const QString &why)
{
    const bool was = runs() || busy();
    // TRACK_APP_MIDNIGHT_R717: the deck stands still, another track, no track at all: the rest of it is over, the ten seconds are not
    const bool plays = gameStays(why), goesOn = countStays(why) || plays;        // (TRACK_APP_GAMES_R733: nor is a game)
    const bool goesHome = goesOn == false && homeFirst(why);     // TRACK_APP_CONTROLSTART_R719
    if (countStays(why) == false)
        m_count.state = CountOff;
    if (why == QLatin1String("idle"))
        m_trackedMs = -1000000;              // TRACK_APP_CONTROLSTART_R719: the deck stands: the word at once
    if (why == QLatin1String("show-off"))
    {
        m_onTop = false;                     // TRACK_APP_ONTOP_R717
        m_bells.till = -1;                   // TRACK_APP_NEWYEAR_R730
        m_topNow = 0.0;
        m_white = m_whiteKey.down = false;   // TRACK_APP_WHITE_R718
        m_whiteGone.stop();
    }
    if (m_landing && why == QLatin1String("stop"))
        m_wait.on = false;                   // ENERGY 0 has just fallen: the start scene
    m_hits.clear();
    m_held.clear();
    m_buttons.clear();                       // (a button whose release never came - another bank, a pulled cable - holds nothing on)
    m_waves.clear();
    m_heard.clear();
    m_cand.clear();
    m_loop.clear();
    m_loopKinds.clear();
    m_restKinds.clear();
    m_candL = m_loopL = 0;
    m_dark.on = m_dark.held = m_land.on = m_wind.on = m_wind.held = m_touch.on = m_touch.down = m_ghost.on = false;
    m_backBeat = m_backOne = m_backAt = -1.0;
    if (m_ball.on)
        ballOff(true);
    if (m_ball.homing)
    {
        // no beat and no frame of ours comes any more: the dark of the way home ends on a clock of its own
        const quint32 id = m_ball.darkId;
        Doc *doc = e->m_doc;
        m_ball.homing = false;
        QTimer::singleShot(1600, e, [this, id, doc]() {
            Function *gone = doc != nullptr && e->m_doc == doc ? doc->function(id) : nullptr;
            if (gone != nullptr && gone->name() == QLatin1String("TRACK R711: control ball dark") && m_ball.homing == false)
                gone->unFlash(doc->masterTimer());
        });
    }
    // TRACK_APP_FIX_R716: LIFT, ROOF, LASER or HARP have the bars' mirrors, up to 24 units off, and give them back here (letGo()): a
    // move, as when a figure stops (TrackEngine::release(), idle()). So the engine's own light on these bars, which rested under his
    // and would be back now or fade out over a bar, goes out first. Where the track plays on (LAST TRACK, a lab) it is back when they stand
    const QSet<QString> mirrored = goesOn ? QSet<QString>() : m_barsMine;      // (TRACK_APP_MIDNIGHT_R717: it keeps them)
    for (const QString &group : mirrored)
    {
        e->r716Dark(group);
        if (why == QLatin1String("show"))
            e->m_darkUntil.insert(group, qMax(e->m_darkUntil.value(group, -1), e->m_lastBeat + 2));
    }
    stop2(why);                              // TRACK_APP_CONTROL2_R713
    pullOff();                               // TRACK_APP_NEXT_R714
    m_pullHas = false;
    stop3(plays == false);                   // TRACK_APP_HANDS_R714 (GAMES_R733)
    if (goesOn == false && goesHome == false)                    // TRACK_APP_MIDNIGHT_R717
        letGo();
    m_landing = false;
    waitClear(false);
    m_state.clear();
    m_next.clear();
    m_toNext = 0;
    m_section = -1;
    m_litFresh.clear();                      // (what a colour is made of may change before the next time)
    if (was)
    {
        log((plays ? QStringLiteral("game-goes-on:") : goesOn ? QStringLiteral("midnight-goes-on:") : QStringLiteral("end:")) + why);
        tell(true);
    }
    tell(false);
}

void TrackControl::refresh()
{
    if (m_awake)
    {
        const qint64 now = e->m_clock.elapsed();
        compose(now);
        show(now);
    }
}

void TrackControl::mirrors(const QString &group, quint32 aim)
{
    // R503: a mirror is told to move. What his hand has lit on these bars may stay lit on the way - unless they come from
    // under his limit, go under it, or come from a place nobody knows: then dark first, and until the motors have had the time.
    // (Also while nothing of CONTROL runs: his next hit asks. Nothing is written here then)
    if (e->m_doc == nullptr || lamps() == false)
        return;
    if (m_barsMine.contains(group))
        return;                              // TRACK_APP_CONTROL2_R713: CONTROL holds them: the engine's new aim waits under it
    Mirrors &m = m_mirrors[group];
    const quint32 stood = e->m_active.value(QStringLiteral("pos:") + group, Function::invalidId());
    const bool low = m.lost || (e->m_riseStage != 0 && e->m_riseGroup == group) || (aim != Function::invalidId() && tooLow(underHome(group, aim)))
                  || (stood != Function::invalidId() && tooLow(underHome(group, stood))) || (m_awake && tooLow(underHome(group)));
    if (aim != Function::invalidId())
        m.lost = false;
    if (low)
        m.lowMs = e->m_clock.elapsed();
    if (m_awake == false || low == false)
        return;
    for (Lamp &lamp : m_lamps)
        if (lamp.kind == Bars && lamp.group == group && lamp.levelOn)
            lampOff(lamp);
}

void TrackControl::barsLow(const QString &group)
{
    // TRACK_APP_FIX_R716: his hand took ENERGY down past 60 %, and the engine lifts the mirrors (laserFaderCheck()). tooLow() reads
    // the slider of the last beat: until the next one his light stood on beams that are under home now. Dark until the motors have
    // had the time (safe()). Those CONTROL holds itself are at home or over it
    if (e->m_doc == nullptr || lamps() == false || m_barsMine.contains(group))
        return;
    const int under = underHome(group);
    const quint32 his = e->r552HomeFor(group);
    if (under == NoHome || under <= 0 || (his != Function::invalidId() && qAbs(under - underHome(group, his)) <= 1))
        return;                              // (his own BARS aim: they may stand there)
    m_mirrors[group].lowMs = e->m_clock.elapsed();
    if (m_awake)
        for (Lamp &lamp : m_lamps)
            if (lamp.kind == Bars && lamp.group == group && lamp.levelOn)
                lampOff(lamp);
}

/* =====================================================================
 *  The frame
 * ===================================================================== */

bool TrackControl::playing() const
{
    return resting() || m_hits.isEmpty() == false || m_waves.isEmpty() == false || m_dark.on || m_land.on || m_wind.on
        || m_touch.on || m_ghost.on || m_ball.on || m_ball.homing || m_loopL > 0 || m_restKinds.isEmpty() == false || m_pictureMs >= 0
        || zoomsOn(e->m_clock.elapsed()) || m_pull.on || plays2() || plays3() || counted()           // TRACK_APP_MIDNIGHT_R717
        || std::any_of(m_turns.constBegin(), m_turns.constEnd(), [this](const Turn &t) {
               return t.on || t.homeMs >= 0 || e->m_clock.elapsed() < qMax(t.homeTill, t.homeLit); });
}

bool TrackControl::runs() const
{
    return m_loopL > 0 || m_ball.on || m_dark.on || m_wind.on || m_touch.on || m_wait.on || m_pull.on || runs2() || m_count.state != CountOff;
}

void TrackControl::wake()
{
    if (m_awake && lamps())
        return;
    if (e->m_doc == nullptr || lamps() == false)
        return;
    m_awake = true;
    m_hueMs = -1000;
    m_litMs = e->m_clock.elapsed();
    m_ran = grid(e->m_clock.elapsed());
    prepare();
    for (Lamp &lamp : m_lamps)
    {
        Function *rest = e->m_doc->function(lamp.rest);
        if (rest == nullptr)
            continue;
        rest->requestAttributeOverride(CONTROL_INTENSITY, 1.0);
        if (rest->isRunning() && rest->stopped())
            rest->stop(FunctionParent::master(), true);
        rest->start(e->m_doc->masterTimer(), FunctionParent::track());
        rest->requestAttributeOverride(CONTROL_INTENSITY, 1.0);
        lamp.restNow = 1.0;
        lamp.levelNow = -1.0;
        lamp.levelOn = false;
        lamp.lit = Function::invalidId();
        lamp.pale = Function::invalidId();   // TRACK_APP_WHITE_R718
    }
    m_timer.start();
}

void TrackControl::letGo()
{
    // everything of CONTROL off the DMX: the room is exactly what the engine draws
    m_timer.stop();
    if (e->m_doc != nullptr && m_awake)      // TRACK_APP_FIX_R716: the bars' light goes before their mirrors do
        for (Lamp &lamp : m_lamps)
            if (lamp.kind == Bars)
                lampOff(lamp);
    off2();                                  // TRACK_APP_CONTROL2_R713
    zoomsOff();
    turnsOff(true);
    if (e->m_doc != nullptr && m_awake)
        for (Lamp &lamp : m_lamps)
        {
            lampOff(lamp);
            lamp.white = false;
            whiteLaser(lamp);                // TRACK_APP_WHITE_R718
            Function *rest = e->m_doc->function(lamp.rest);
            if (rest != nullptr)
            {
                rest->requestAttributeOverride(CONTROL_INTENSITY, 1.0);
                if (rest->stopped() == false)        // (TRACK_APP_CONTROL2_R713: also one that was started just now and has not run yet)
                    rest->stop(FunctionParent::master());
            }
            lamp.restNow = 1.0;
        }
    pictureOff();
    m_awake = m_goesHome = false;
    m_topNow = m_onTop ? 1.0 : 0.0;          // TRACK_APP_ONTOP_R717: from his next touch
    m_topMs = -1;
    m_topPads.clear();
    for (Lamp &lamp : m_lamps)
        lamp.his = lamp.hisNow = false;
    const QSet<QString> held = m_holds;
    m_holds.clear();
    m_rest.clear();
    m_over = false;
    for (const QString &group : held)
        e->padDarkMask(group);
}

void TrackControl::lampOff(Lamp &lamp)
{
    if (lamp.levelOn)
    {
        Function *level = e->m_doc->function(lamp.level);
        if (level != nullptr)
        {
            level->requestAttributeOverride(CONTROL_INTENSITY, 0.0);
            level->unFlash(e->m_doc->masterTimer());
        }
        lamp.levelOn = false;
        lamp.levelNow = -1.0;
    }
    if (lamp.lit != Function::invalidId() && lamp.kind != Laser)
    {
        Function *lit = e->m_doc->function(lamp.lit);
        if (lit != nullptr)
            lit->unFlash(e->m_doc->masterTimer());
        lamp.lit = Function::invalidId();
    }
}

void TrackControl::pictureKeep(Lamp &lamp)
{
    // what stood on the animation laser, in the dark, before CONTROL's picture: a channel keeps the last value it was given
    // (LTP), and not every programme of his sets every channel
    Function *old = e->m_doc->function(lamp.before);
    if (old != nullptr && old->flashing())
        old->unFlash(e->m_doc->masterTimer());
    lamp.stood.clear();
    Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    if (fxi == nullptr)
        return;
    const QList<Universe *> ua = e->m_doc->inputOutputMap()->claimUniverses();
    if (fxi->universe() < quint32(ua.count()) && ua.at(int(fxi->universe())) != nullptr)
        for (quint32 ch = 0; ch < fxi->channels(); ch++)
            lamp.stood.append(ua.at(int(fxi->universe()))->preGMValue(int(fxi->address() + ch)));
    e->m_doc->inputOutputMap()->releaseUniverses(false);
}

void TrackControl::pictureOff()
{
    // CONTROL's picture goes, and what stood there before it stands there again - but for what the engine's own programme,
    // when that is why it goes, sets itself
    if (m_pictureMs >= 0 && e->m_doc != nullptr)
        for (Lamp &lamp : m_lamps)
        {
            if (lamp.kind != Laser || lamp.lit == Function::invalidId())
                continue;
            Function *lit = e->m_doc->function(lamp.lit);
            if (lit != nullptr)
                lit->unFlash(e->m_doc->masterTimer());
            lamp.lit = Function::invalidId();
            Fixture *fxi = e->m_doc->fixture(lamp.fixture);
            Function *old = e->m_doc->function(lamp.before);
            if (fxi == nullptr || lamp.stood.count() != int(fxi->channels()) || (old != nullptr && old->flashing()))
                continue;
            QSet<quint32> theirs;
            theirs.insert(e->dimmerChannel(fxi));
            bool all = false;
            for (const char *what : { "mot:", "col:" })
            {
                const quint32 id = e->m_active.value(QLatin1String(what) + lamp.group, Function::invalidId());
                Function *f = id != Function::invalidId() ? e->m_doc->function(id) : nullptr;
                const Scene *scene = qobject_cast<const Scene *>(f);
                all = all || (f != nullptr && scene == nullptr);
                const QList<SceneValue> values = scene != nullptr ? scene->values() : QList<SceneValue>();
                for (const SceneValue &sv : values)
                    if (sv.fxi == lamp.fixture)
                        theirs.insert(sv.channel);
            }
            if (all)
                continue;                    // (a chaser: its steps set what they need)
            Scene *was = e->r497BloomScene(lamp.before, QStringLiteral("TRACK R711: control before %1").arg(lamp.dmx));
            if (was == nullptr)
                continue;
            for (quint32 ch = 0; ch < fxi->channels(); ch++)
                if (theirs.contains(ch) == false)
                    was->setValue(SceneValue(lamp.fixture, ch, lamp.stood.at(int(ch))));
            lamp.before = was->id();
            lamp.stood.clear();
            if (was->values().isEmpty())
                continue;
            was->setBlendMode(Universe::ReplaceBlend);
            was->flash(e->m_doc->masterTimer(), true, true);
            const quint32 id = was->id();
            Doc *doc = e->m_doc;
            QTimer::singleShot(100, e, [this, id, doc]() {
                Function *f = doc != nullptr && e->m_doc == doc ? doc->function(id) : nullptr;
                if (f != nullptr && f->name().startsWith(QLatin1String("TRACK R711: control before")))
                    f->unFlash(doc->masterTimer());
            });
        }
    m_pictureMs = -1;
    m_picture = Function::invalidId();
}

void TrackControl::frame()
{
    if (m_awake == false || e->m_docTimer.isActive())
        return;
    if (ready())
        m_goesHome = false;
    else if (countStays(QStringLiteral("show")) == false && gameStays(QStringLiteral("show")) == false && homing() == false)          // (TRACK_APP_MIDNIGHT_R717: it needs no track. R719: nor do the heads' ways home)
    {
        stop(QStringLiteral("show"));
        return;
    }
    const qint64 now = e->m_clock.elapsed();
    // a finger or a phone that is gone lets go by itself
    const QList<int> kinds = m_held.keys();
    for (int kind : kinds)
        if (holding(kind) == false)
            pad(nameOf(kind), false);
    if (m_dark.on && m_dark.held && holding(FingerDark) == false)
        dark(false);
    if (m_wind.on && m_wind.held && holding(FingerWind) == false)
        wind(false);
    if (m_touch.on && m_touch.down && now - m_touch.heardMs > touchMost())
        touchGone(2);                        // (R713: whoever's it was)
    if (stalled(now))
    {
        // the deck stands still: no 1 will come. The light is back now; what goes round waits for the music
        const bool was = m_dark.on || m_wind.on || resting() || (m_ball.on && (m_ball.lit == false || m_ball.leaving));
        if (m_ball.on && (m_ball.lit == false || m_ball.leaving))
            ballOff(true);                   // ... its heads would wait in the dark for a 1 that does not come
        m_buttons.clear();                   // (a button says nothing more until it is pressed again)
        m_hits.clear();
        m_held.clear();
        m_waves.clear();
        m_restKinds.clear();
        m_dark.on = m_dark.held = m_land.on = m_wind.on = m_wind.held = m_touch.on = m_touch.down = m_ghost.on = false;
        m_backBeat = m_backOne = m_backAt = -1.0;
        if (was)
            tell(false);
    }
    else
    {
        const qreal at = played(now), here = grid(now);
        if (here > m_ran)
        {
            loopRun(m_ran, here);
            m_ran = here;
        }
        if (m_ghost.on && at > m_ghost.till)
            m_ghost.on = false;
        if (m_touch.on && m_touch.down && m_touch.two == false && (m_touch.wrote < 0.0 || at - m_touch.wrote > 0.12))
        {
            Played p;                        // AGAIN hears where the finger goes
            p.at = here - m_touch.late;
            p.what = 1;
            p.x = m_touch.x;
            p.y = m_touch.y;
            heard(p);
            m_touch.wrote = at;
        }
        barsWait(now, at);
        for (int i = int(m_hits.count()) - 1; i >= 0; i--)
            if (at - m_hits.at(i).at > (m_hits.at(i).longOne ? 5.0 : 1.3))
                m_hits.removeAt(i);
        for (int i = int(m_waves.count()) - 1; i >= 0; i--)
            if (at - m_waves.at(i).at > m_waves.at(i).beats + 1.5)
                m_waves.removeAt(i);
    }
    if (m_ball.homing && qreal(now) - m_ball.home > qMax(1600.0, 3.0 * beatMs()))
    {
        Function *gone = e->m_doc->function(m_ball.darkId);
        if (gone != nullptr)
            gone->unFlash(e->m_doc->masterTimer());
        m_ball.homing = false;
        ballHome(now);                       // TRACK_APP_CONTROLSTART_R719
    }
    countFrame(now);                         // TRACK_APP_MIDNIGHT_R717
    frame2(now);                             // TRACK_APP_CONTROL2_R713
    pullFrame(now);                          // TRACK_APP_NEXT_R714
    frame3(now);                             // TRACK_APP_HANDS_R714
    turns(now);
    zooms(now);
    compose(now);
    show(now);
    if (playing() == false)
        letGo();
    if ((m_shown || runs()) && now - m_movedMs >= 50)
        tell(true);
}

void TrackControl::barsWait(qint64 now, qreal at)
{
    // a hit on the bars that fell while their mirrors were too low comes the moment they are inside - within a beat: later it
    // is a flash nobody asked for
    int last = -1;
    for (int i = 0; i < m_hits.count(); i++)
        if (m_hits.at(i).kind == Bars && (last < 0 || m_hits.at(i).at >= m_hits.at(last).at))
            last = i;
    bool shut = false;
    QSet<QString> asked;
    for (const Lamp &lamp : std::as_const(m_lamps))
        if (last >= 0 && lamp.kind == Bars && lampOn(lamp) && asked.contains(lamp.group) == false)
        {
            asked.insert(lamp.group);
            shut = shut || safe(lamp.group, now) == false;
        }
    if (shut)
    {
        m_shutAt = m_shutAt < 0.0 ? at : m_shutAt;
        return;
    }
    if (last >= 0 && m_shutAt >= 0.0 && m_hits.at(last).at >= m_shutAt - 0.02 && at - m_hits.at(last).at <= 1.0)
        m_hits[last].at = at;
    m_shutAt = -1.0;
}

qreal TrackControl::glow() const
{
    // the heads while he plays: steady, and never brighter than they are by themselves in this kind of section. Nothing glows
    // where the dark is the point: DARK TO THE 1, the lit ball, a throw on its way, WIND UP, the music's own dark (and STUTTER's)
    // - and under BLACKOUT, where the room is empty (R712)
    if (m_dark.on || m_wind.on || (m_ball.on && m_ball.lit) || e->m_autoDark || e->m_blackout)
        return 0.0;
    if (starts())
        return qMin(qreal(CONTROL_REST_LEAST), e->m_startLevel);                 // TRACK_APP_CONTROLSTART_R719: never brighter than they stand there
    if (isDrop(m_state) || m_state == QLatin1String("build"))
        return CONTROL_REST_HEADS;
    return CONTROL_REST_LEAST + (CONTROL_REST_HEADS - CONTROL_REST_LEAST) * qBound(0.0, (e->m_faderReal - 0.35) / 0.50, 1.0);
}

void TrackControl::compose(qint64 now)
{
    // the room now: every lamp's share of the engine's own light (m), CONTROL's light on it (l) and its colour. The mockup's
    // light(), in its order
    const bool still = stalled(now);
    const qreal at = played(now), in = within(now);
    const bool laserOn = onStage(Laser) && e->m_blackout == false;           // (R712: under BLACKOUT the engine's laser is as dark as the rest)
    if (now - m_hueMs >= 50 || now < m_hueMs)
    {
        // the room's two colours, asked for twenty times a second
        m_hueMs = now;
        m_hues.clear();
        m_others.clear();
        m_whites.clear();                    // TRACK_APP_WHITE_R718
        for (const Lamp &p : std::as_const(m_lamps))
            if (m_hues.contains(p.group) == false)
            {
                m_hues.insert(p.group, hue(p.group));
                m_others.insert(p.group, partner(p.group));
            }
    }
    const QHash<QString, QString> &hues = m_hues, &others = m_others;
    for (Lamp &p : m_lamps)
    {
        p.m = 1.0;
        p.l = 0.0;
        p.eyes = 0xFF;
        p.colour = hues.value(p.group);
        p.white = false;
    }
    for (Turn &t : m_turns)
        t.drawn = 0.0;                       // TRACK_APP_FOLLOW_R728
    // (TRACK_APP_WHITE_R718: `pale`: this light is his, and white. The colour itself comes last: whites())
    auto raise = [](Lamp &p, qreal v, const QString &colour, bool pale = false) {
        if (v > p.l)
        {
            p.l = v;
            p.colour = colour;
            p.eyes = 0xFF;
            p.white = pale;
        }
    };
    auto all = [this](qreal f) {
        for (Lamp &p : m_lamps)
        {
            p.m *= f;
            p.l *= f;
        }
    };
    // the engine's own light rests - on these lamp types, or on all: out, and the heads glow (not those SOLO has taken out, nor
    // those the engine's own ball has turned to it)
    const qreal soft = glow() * (1.0 - m_topNow);            // (TRACK_APP_ONTOP_R717: in a room that plays on nothing glows)
    auto glows = [&](Lamp &p, qreal v) {
        if (p.kind == Heads && soloed(p) == false && e->r493DiscoHolds(p.fixture) == false)
            raise(p, v, hues.value(p.group));
    };
    auto aside = [&](qreal heads, qreal own) {
        for (Lamp &p : m_lamps)
        {
            p.m = 0.0;
            p.l *= own;
            glows(p, heads);
        }
    };
    // the first beat of a landing (DARK's 1, WIND UP) and of every drop is the whole room's, also when he still holds a pad or
    // plays on: his hits come on top, and the rest is out again from the next beat. (R712: under BLACKOUT a drop has no room to
    // light, only the landing of his own is seen)
    const bool landing = (m_land.on && at - m_land.at < 0.9995) || (isDrop(m_state) && m_beat == m_section && e->m_blackout == false && starts() == false);        // (R719)
    // a throw on its way: a wave is only seen in the dark. One that goes round in AGAIN for minutes: as under the pads
    bool thrown = false, comesRound = false;
    for (const Wave &w : std::as_const(m_waves))
        if (at >= w.at && at - w.at < w.beats - 0.01)
            (w.loop ? comesRound : thrown) = true;
    // a lamp type that goes round in AGAIN is his: the engine's own light on it rests (till the 1 after he has tapped it off),
    // the others play on
    const QSet<int> &his = m_loopL > 0 ? m_loopKinds : m_restKinds;
    if (still == false)
        for (Lamp &p : m_lamps)
            if (looped(his, p) && (p.kind != Laser || lampOn(p)))      // TRACK_APP_LASERSWITCH_R712: a loop that may not light it leaves it to the engine
            {
                p.m = 0.0;
                glows(p, soft);
            }
    under(at, in);                           // TRACK_APP_CONTROL2_R713: a poured colour, his line
    pullUnder(at);                           // TRACK_APP_NEXT_R714: two looks in the room
    // the landing. (STUTTER is his hand too: it chops the landing and WIND UP as it chops the room)
    const bool chopped = e->m_stutter && e->m_autoDark;
    if (m_land.on && chopped == false)
        for (Lamp &p : m_lamps)
        {
            if (p.kind == Laser || (p.kind == Bars && laserOn) || soloed(p) || (m_land.soft && p.kind != Heads))
                continue;
            const qreal y = p.kind == Minis ? 0.04 : p.rowY;
            const qreal x = at - m_land.at - (m_land.out ? y * 0.95 : 0.0);
            if (x < 0.0)
                p.m = p.l = 0.0;             // the burst has not reached it yet
            else
            {
                // the engine's own programmes light a strobe lamp or two at a time, and the bars two and two: on the landing's
                // first beat every lamp of them is CONTROL's (never bars that may not be lit now), from the next the programme's
                if (x < 0.9995 && (p.kind == Strobes || p.kind == Minis || (p.kind == Bars && safe(p.group, now))))
                    p.m = 0.0;
                raise(p, std::exp(-1.25 * x), p.kind == Strobes ? others.value(p.group) : hues.value(p.group),
                      m_land.his && m_white && x < 0.9995);      // (R718: a bang of his own: its first beat, from the next one the room is the engine's)
            }
        }
    topRooms();                              // TRACK_APP_ONTOP_R717: the room without his hand
    // WIND UP: the wall comes from the back; what is left hits closer and closer in a build
    if (m_wind.on)
    {
        const qreal p0 = qBound(0.0, (at - m_wind.at) / m_wind.beats, 1.0), wall = 1.0 - 0.82 * p0;
        const int n = m_wind.build ? (p0 < 0.3 ? 1 : p0 < 0.62 ? 2 : 4) : 1;
        const qreal f = in * n - std::floor(in * n), v = chopped ? 0.0 : (0.55 + 0.45 * p0) * std::exp(-(1.6 + 0.4 * n) * f);
        for (Lamp &p : m_lamps)
        {
            p.m = 0.0;
            p.l = p.kind == Laser || soloed(p) ? 0.0 : p.kind == Minis || p.rowY <= wall ? v : 0.0;
            p.colour = p.kind == Strobes ? others.value(p.group) : hues.value(p.group);
            p.white = m_white;               // TRACK_APP_WHITE_R718
            p.eyes = 0xFF;
            if (p.kind == Bars)
            {
                p.eyes = 0;
                for (int eye = 0; eye < 8; eye += 2)
                    if ((eyeY(p.y, eye) + eyeY(p.y, eye + 1)) / 2.0 <= wall)
                        p.eyes |= 3 << eye;
                p.l = p.eyes != 0 && soloed(p) == false ? v : 0.0;
            }
        }
    }
    // the lit ball, the dark, a throw: nothing but what he plays
    if ((m_ball.on && m_ball.lit) || m_dark.on || (thrown && landing == false))
        all(0.0);
    // his fingers: the rest is out, the heads glow
    else if ((resting() || comesRound) && landing == false)
        aside(soft, m_wind.on ? CONTROL_REST_WIND : 0.0);
    stands(at, in, thrown && landing == false);              // TRACK_APP_CONTROL2_R713: SPOT, CROWD, LIFT, ROOF
    // the light where the finger is
    const bool finger = m_touch.on && m_touch.lit;
    if ((finger || m_ghost.on) && landing == false)
    {
        const qreal fx = finger ? m_touch.x : m_ghost.x, fy = finger ? m_touch.y : m_ghost.y;
        const qreal pump = quiet() ? 1.0 : 0.5 + 0.5 * std::exp(-2.6 * in);
        const bool pale = finger ? m_white : m_ghost.white;      // TRACK_APP_WHITE_R718
        qreal head = 9.0, strobe = 9.0;
        for (const Lamp &p : std::as_const(m_lamps))
        {
            if (lampOn(p) == false)
                continue;
            const qreal d = reach(p.x, p.y, fx, fy);
            if (p.kind == Heads)
                head = qMin(head, d);
            else if (p.kind == Strobes)
                strobe = qMin(strobe, d);
        }
        aside(0.0, 0.0);
        for (Lamp &p : m_lamps)
        {
            const qreal d = reach(p.x, p.y, fx, fy);
            const QString own = hues.value(p.group);
            if (finger && m_touch.two && p.kind != Heads)
                continue;                    // TRACK_APP_CONTROL2_R713: page 2's finger turns heads, nothing else
            if (p.kind == Heads)
            {
                // the ones that turn to him are full where their light meets his finger; the others follow in the dark (R728). Without aims
                // (another rig): by how near each hangs, and the others glow
                const qreal w = qMax(0.0, d - head * 0.8);
                Turn *t = turnOf(p.fixture);
                if (t != nullptr && t->on && t->hand != HandNot)
                    t->drawn = t->shine * pump;                      // TRACK_APP_FOLLOW_R728
                raise(p, m_turns.isEmpty() ? std::exp(-(w * w) / (2.0 * 0.15 * 0.15)) * pump
                                           : t == nullptr || t->on == false ? 0.0 : t->hand != HandNot ? t->drawn : t->there * pump, own, pale);
                if (t == nullptr || (t->on && t->hand == HandNot))
                    glows(p, qMin(CONTROL_REST_TOUCH, soft));
            }
            else if (p.kind == Strobes)
            {
                p.l = d <= strobe + 1e-9 && strobe < 0.2 ? 0.6 * pump : 0.0;
                p.colour = own;
                p.white = pale;
            }
            else if (p.kind == Bars)
            {
                int eyes = 0;
                qreal best = 0.0;
                for (int eye = 0; eye < 8 && (p.shelf == false || fx > 0.4); eye += 2)
                {
                    const qreal dy = qAbs((eyeY(p.y, eye) + eyeY(p.y, eye + 1)) / 2.0 - fy);
                    if (dy >= 0.075)
                        continue;
                    eyes |= 3 << eye;
                    best = qMax(best, (1.0 - dy / 0.09) * pump);
                }
                p.l = best;
                p.colour = own;
                p.white = pale;
                p.eyes = eyes;
            }
            else if (p.kind == Minis)
            {
                p.l = d < 0.16 ? pump : 0.0;
                p.colour = own;
                p.white = pale;
            }
            p.his = p.l > (p.kind == Heads ? 0.05 : 0.0);        // TRACK_APP_ONTOP_R717: (a head that turns to him is his by its aim)
        }
    }
    standsAgain();                           // TRACK_APP_CONTROL2_R713: ... and what stands beside it
    compose3();                              // TRACK_APP_HANDS_R714: page 3's plays
    countCompose(now);                       // TRACK_APP_MIDNIGHT_R717: the room is the count's; only a pad and a throw of his lie over it
    // the waves
    for (const Wave &w : std::as_const(m_waves))
    {
        const qreal x = at - w.at;
        if (x < 0.0)
            continue;
        for (Lamp &p : m_lamps)
        {
            if (p.kind == Laser || (p.kind == Bars && laserOn))
                continue;
            const qreal along = ((p.kind == Bars ? 0.7 : p.x) - w.x) * roomShape * w.dx + (p.y - w.y) * w.dy;
            if (along < -0.07)
                continue;                    // behind his hand
            const qreal since = x - qBound(0.0, along / w.len, 1.0) * w.beats;
            const qreal g = since < -0.05 * w.beats ? 0.0 : since < 0.0 ? 1.0 : std::exp(-since / (0.2 * w.beats));
            raise(p, g > 0.02 ? g : 0.0, p.kind == Minis ? hues.value(p.group) : others.value(p.group), w.loop ? w.white : m_white);
            p.his = p.his || g > 0.02;       // TRACK_APP_ONTOP_R717: while the crest is on it
        }
    }
    // the hits
    for (const Hit &h : std::as_const(m_hits))
    {
        const qreal v = fallOf(h.longOne, at - h.at);
        if (v <= 0.0)
            continue;
        for (Lamp &p : m_lamps)
            if (h.kind >= PlaceBack ? struck(h, p) : p.kind == h.kind && (h.place < 0 || h.place == p.place))
                raise(p, p.kind == Laser ? (v > 0.18 ? 1.0 : 0.0) : v, h.kind >= PlaceBack ? hues.value(p.group) : h.colour,
                      h.white < 0 ? m_white : h.white > 0);
    }
    if (m_held.contains(Laser) && in < 0.8)
        for (Lamp &p : m_lamps)
            if (p.kind == Laser)
            {
                p.l = 1.0;
                p.white = m_white;           // TRACK_APP_WHITE_R718
            }
    if (counted())
        for (Lamp &p : m_lamps)
            if (p.kind == Laser)
                p.l = 0.0;                   // TRACK_APP_MIDNIGHT_R717: the count has the bars: a pad of his over it does not light the other laser type
    // TRACK_APP_FOLLOW_R728: whatever else lights a head that his finger turns (a pad, a throw, a drop's first beat): only where it stands right
    for (const Turn &t : std::as_const(m_turns))
        if (t.on && t.hand != HandNot)
            for (Lamp &p : m_lamps)
                if (p.fixture == t.fixture)
                {
                    const qreal k = t.ready ? trackFollowLight(t.off) : 0.0;
                    p.m *= k;
                    p.l = qMax(qMin(p.l, t.drawn), p.l * k);
                }
    topMine(m_dark.on || m_wind.on || counted() || hushed3());           // TRACK_APP_ONTOP_R717: the lamps he does not play are the room's
    // a head on its way back to the engine's aim: the less light the longer it still has to swing
    for (const Turn &t : std::as_const(m_turns))
        if (t.on == false && (t.homeMs >= 0 || now < qMax(t.homeTill, t.homeLit)))
        {
            const qreal v = starts() || now >= t.homeTill ? homeLight(t, now)
                          : t.shy ? (t.homeMs >= 0 ? 0.0 : trackFollowLight(t.homeOff * qreal(t.homeTill - now) / qreal(qMax(qint64(1), t.homeTill - t.homeFrom))))        // (R728: dark but for the last bit)
                          : qMax(t.open, t.homeMs >= 0 ? 0.12 : swingLight(t.homeOff * qreal(t.homeTill - now) / qreal(qMax(qint64(1), t.homeTill - t.homeFrom))));
            for (Lamp &p : m_lamps)
                if (p.fixture == t.fixture)
                {
                    p.m *= v;
                    p.l *= v;
                }
        }
    // the ball's heads belong to the ball, from the first dark to the last
    if (m_ball.on || m_ball.homing)
        for (Lamp &p : m_lamps)
            if (p.kind == Heads && m_ball.heads.contains(p.fixture))
            {
                p.l = 0.0;
                if (m_ball.on)
                    p.m = 0.0;
            }
    inks();                                  // TRACK_APP_CONTROL2_R713: a lamp that has been poured on shows that colour
    whites();                                // TRACK_APP_WHITE_R718: ... but what he plays while WHITE is on
}

void TrackControl::show(qint64 now)
{
    MasterTimer *timer = e->m_doc->masterTimer();
    // TRACK_APP_CONTROL_R712: his BLACKOUT is the engine's light, all of it, and his hand's is lit over it: the closing and DROP
    // HIT's own dark before the drop lie over both
    // (TRACK_APP_MIDNIGHT_R717: the count is lit over DROP HIT's dark too)
    const bool black = e->m_closingDim <= 0.0 || (e->m_blackout && e->m_hitDark && counted() == false);
    QHash<QString, bool> open;               // the lasers' own safety, once a frame
    QSet<QString> holds;
    QHash<QString, qreal> rest, room;
    bool over = false, othersHis = false;
    // first what may be lit at all
    for (Lamp &p : m_lamps)
    {
        const bool his = full(p.group);                  // FLASH, or his pad: full, nothing of ours on it
        if (black || his || lampOn(p) == false)
            p.l = 0.0;
        if (his)
            p.m = 1.0;
        if (p.kind == Laser)
        {
            p.m = p.m >= 0.5 ? 1.0 : 0.0;                // a switch: a fraction is whatever the lamp makes of it
            p.l = p.l > 0.0 && e->aniMasterOn() && e->m_groupTrim.value(p.group, 1.0) > 0.01 ? 1.0 : 0.0;
        }
        if (p.l > 0.0 && (p.kind == Bars || p.kind == Laser))
        {
            if (open.contains(p.group) == false)
                open.insert(p.group, safe(p.group, now));
            if (open.value(p.group) == false)
                p.l = 0.0;
        }
        if (p.kept && black == false && his == false)
            holds.insert(p.group);                       // TRACK_APP_HANDS_R714
        if (p.l > 0.004)
        {
            holds.insert(p.group);
            m_litMs = now;
        }
        over = over || (p.mild == false && (p.m < 0.999 || p.l > 0.004));
    }
    // the animation laser's picture: its own programme when it is on stage, else one of ours, two frames in the dark first
    bool laserStage = false, laserWanted = false;
    for (const Lamp &p : std::as_const(m_lamps))
        if (p.kind == Laser)
        {
            laserStage = laserStage || (e->m_blackout == false && e->m_cast.contains(p.group)       // (R712: BLACKOUT's mask has emptied it)
                                        && (e->m_active.contains(QStringLiteral("mot:") + p.group)
                                            || e->m_active.contains(QStringLiteral("col:") + p.group)));
            laserWanted = laserWanted || p.l > 0.0;
        }
    if (laserStage || (m_pictureMs >= 0 && laserWanted == false && played(now) - m_pictureUsed > CONTROL_KEEP) || (m_pictureMs >= 0 && black))
    {
        pictureOff();
    }
    else if (laserWanted && m_pictureMs < 0)
    {
        for (Lamp &p : m_lamps)
            if (p.kind == Laser)
            {
                if (m_pictureMs < 0)
                    m_picture = laserPicture(p.group);
                p.lit = litScene(p, p.colour, 0xFF);
                pictureKeep(p);
                Function *lit = e->m_doc->function(p.lit);
                if (lit != nullptr)
                    lit->flash(timer, true, true);
                m_pictureMs = now;
            }
    }
    // the groups that are his now: the music's own dark mask steps off them (the filter keeps the engine's light down)
    const QSet<QString> was = m_holds;
    m_holds = holds;
    if (was != holds)
    {
        QSet<QString> turned = was;
        turned.unite(holds);
        for (const QString &group : std::as_const(turned))
            if (was.contains(group) != holds.contains(group))
                e->padDarkMask(group);
    }
    for (Lamp &p : m_lamps)
    {
        if (e->m_autoDark && holds.contains(p.group) && full(p.group) == false)
            p.m = 0.0;
        rest.insert(p.group, qMin(p.m, rest.value(p.group, 1.0)));
        if (m_topNow > 0.0 && p.his == false)            // TRACK_APP_ONTOP_R717: the group's lamps that are the room's have the word
            room.insert(p.group, qMin(p.m, room.value(p.group, 1.0)));
        othersHis = othersHis || p.hisNow != (p.his && m_topNow > 0.0);
        p.hisNow = p.his && m_topNow > 0.0;
        if (qAbs(p.m - p.restNow) > 0.002 || (p.m != p.restNow && (p.m == 0.0 || p.m == 1.0)))
        {
            Function *f = e->m_doc->function(p.rest);
            if (f != nullptr)
            {
                if (f->isRunning() == false || f->stopped())
                {
                    if (f->isRunning())
                        f->stop(FunctionParent::master(), true);
                    f->start(timer, FunctionParent::track());
                }
                f->requestAttributeOverride(CONTROL_INTENSITY, p.m);
            }
            p.restNow = p.m;
        }
        qreal out = p.l * e->masterOut() * e->m_groupTrim.value(p.group, 1.0) * colourOut(p);
        if (p.kind == Laser)
            whiteLaser(p, m_pictureMs >= 0 && now - m_pictureMs < qint64(MasterTimer::tick()));     // TRACK_APP_WHITE_R718: before it is lit
        if (p.kind == Laser)
            out = p.l > 0.0 && (laserStage || (m_pictureMs >= 0 && now - m_pictureMs >= 2 * qint64(MasterTimer::tick()))) ? 1.0 : 0.0;
        if (out <= 0.004)
        {
            if (tintOn(p) == false)          // TRACK_APP_CONTROL2_R713
                lampOff(p);
            continue;
        }
        if (p.kind != Laser)
        {
            // its colour: over an engine's light that is down, or on a lamp the engine has dark. On a lamp of the engine's own
            // picture at full the engine's colour stays, and CONTROL only lifts the level
            // (TRACK_APP_WHITE_R718: white is white on it all the same)
            const bool lifts = p.m >= 0.999 && p.white == false && e->m_cast.contains(p.group) && e->m_autoDark == false && e->m_blackout == false
                            && (e->m_active.contains(QStringLiteral("col:") + p.group) || e->m_active.contains(QStringLiteral("mot:") + p.group));
            const quint32 want = lifts ? tinted(p) : litScene(p, p.colour, p.eyes);
            if (want == Function::invalidId() && lifts == false)
            {
                lampOff(p);
                continue;
            }
            if (want != p.lit)
            {
                Function *next = e->m_doc->function(want), *old = e->m_doc->function(p.lit);
                if (next != nullptr)
                    next->flash(timer, true, true);
                if (old != nullptr)
                    old->unFlash(timer);
                p.lit = want;
                if (p.white && p.litWhite == false && p.levelOn)
                    p.whiteMs = now;                     // TRACK_APP_WHITE_R718
                p.litWhite = p.white;
            }
            // (TRACK_APP_WHITE_R718: a level is on the lamp a tick before a colour is: a white hit out of the glow would begin in the glow's
            // colour, at full. So it waits for its white, and never sinks meanwhile)
            if (p.white && p.levelOn && now - p.whiteMs < 3 * qint64(MasterTimer::tick()) / 2)
                out = qMin(out, p.levelNow);
        }
        Function *level = e->m_doc->function(p.level);
        if (level == nullptr)
            continue;
        if (qAbs(out - p.levelNow) > 0.002 || p.levelOn == false)
        {
            level->requestAttributeOverride(CONTROL_INTENSITY, qBound(0.0, out, 1.0));
            p.levelNow = out;
        }
        if (p.levelOn == false)
        {
            level->flash(timer, true, false);            // the brighter of the two: never a step where one takes over from the other
            p.levelOn = true;
        }
    }
    for (QHash<QString, qreal>::const_iterator it = room.constBegin(); it != room.constEnd(); ++it)
        rest.insert(it.key(), it.value());   // TRACK_APP_ONTOP_R717
    m_rest = rest;
    e->r730His();                            // TRACK_APP_NEWYEAR_R730
    if (m_ball.on)
    {
        whiteBall();                         // TRACK_APP_WHITE_R718
        Function *look = e->m_doc->function(m_ball.look);
        const bool dark = m_ball.lit == false || black || m_dark.on || e->m_groupOff.contains(m_ball.group) || full(m_ball.group);
        if (look != nullptr)
            look->requestAttributeOverride(CONTROL_INTENSITY, dark ? 0.0 : qBound(0.0, e->masterOut() * e->m_groupTrim.value(m_ball.group, 1.0), 1.0));
    }
    if (over != m_over)
    {
        m_over = over;                       // the engine's own flashed pictures step aside, or are back
        e->r497BloomFrame(now);
        e->r498RushFrame(now);
        e->r507SuckApply();
        e->r509PauseFrame(now);
        e->r493DiscoLevel();
    }
    else if (othersHis)
        topTurned();                         // TRACK_APP_ONTOP_R717
}

/* =====================================================================
 *  The page and the log
 * ===================================================================== */

QStringList TrackControl::held() const
{
    QStringList out;
    for (int kind = 0; kind < Minis; kind++)
        if (m_held.contains(kind))
            out << QLatin1String(kindNames[kind]);
    for (int place = PlaceBack; place < PlaceEnd; place++)
        if (m_held.contains(place))
            out << nameOf(place);            // TRACK_APP_CONTROL2_R713
    return out;
}

void TrackControl::setShown(bool on)
{
    if (on == m_shown)
        return;
    m_shown = on;
    if (on && e->m_doc != nullptr && (ready() || countReady()) && m_awake == false && lamps())
        prepare();                           // the scenes are there before his first touch
    tell(true);
    tell(false);
}

void TrackControl::setPhone(bool on)
{
    // TRACK_APP_CONTROL_PHONE3_R714: said again as long as it is up (trackphone3.cpp). The scenes are there before its first touch, as when the
    // card on the desk opens, and NEXT's strip has its look. The card itself knows nothing of it
    m_phone = on;
    if (on == false || (m_phoneKey.isEmpty() == false && m_phoneKey == m_lampKey) || e->m_doc == nullptr || (ready() || countReady()) == false || lamps() == false)
        return;
    m_phoneKey = m_lampKey;
    if (m_awake == false)
        prepare();
}

void TrackControl::tell(bool moved)
{
    if (moved)
    {
        m_movedMs = e->m_clock.elapsed();
        emit e->controlMoved();
        return;
    }
    QString now;
    now = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9").arg(ready()).arg(types(true).join(QLatin1Char('+')))
          .arg(held().join(QLatin1Char('+'))).arg(darkDrop() ? -darkBeats() : darkBeats()).arg(againBars()).arg(againOn()).arg(windBeats())
          .arg(windTo()).arg(ballState())
        + QStringLiteral("|%1|%2|%3|%4|%5|%6|%7").arg(runs()).arg(m_shown).arg(m_next).arg(m_candAt).arg(m_wait.on)
          .arg(m_wait.one).arg(waitKeys().join(QLatin1Char('+')));
    now += pullTold() + told2() + told3();                // TRACK_APP_CONTROL2_R713, TRACK_APP_HANDS_R714
    m_bells.told = bells();                               // TRACK_APP_NEWYEAR_R730
    if (m_bells.told)
        now += QStringLiteral("|bell%1").arg(m_bells.n);
    m_countTold = countReady();
    m_whyTold = why();                       // TRACK_APP_CONTROLSTART_R719
    now += QStringLiteral("|%1|%2|%3|%4|%5").arg(m_count.state).arg(m_countTold).arg(m_onTop).arg(m_white).arg(m_whyTold);        // TRACK_APP_MIDNIGHT_R717, TRACK_APP_ONTOP_R717, TRACK_APP_WHITE_R718
    if (now == m_told)
        return;
    m_told = now;
    emit e->controlChanged();
}

void TrackControl::log(const QString &what)
{
    if (e->m_testTrack == false)
        e->logSignal(QStringLiteral("sig:control:") + what          // TRACK_APP_WIRELOG_R726: and whose hand (the desk's page: no word)
                     + (m_hand == HandPhone ? QStringLiteral("@phone") : m_hand == HandButton ? QStringLiteral("@pad") : QString()));
}

/* =====================================================================
 *  TrackEngine's side of it: what the page, the phone and a controller call
 * ===================================================================== */

bool TrackEngine::controlReady() const { return m_control->ready(); }
QStringList TrackEngine::controlTypes() const { return m_control->types(false); }
QStringList TrackEngine::controlOn() const { return m_control->types(true); }
QStringList TrackEngine::controlHeld() const { return m_control->held(); }
bool TrackEngine::controlShown() const { return m_control->shown(); }
void TrackEngine::setControlShown(bool on) { m_control->setShown(on); }
void TrackEngine::controlPhone(bool on) { m_control->setPhone(on); }
bool TrackEngine::controlRuns() const { return m_control->runs(); }
int TrackEngine::controlDarkBeats() const { return m_control->darkBeats(); }
bool TrackEngine::controlDarkDrop() const { return m_control->darkDrop(); }          // TRACK_APP_LANDDROP_R726
int TrackEngine::controlAgainBars() const { return m_control->againBars(); }
bool TrackEngine::controlAgainOn() const { return m_control->againOn(); }
QVariantList TrackEngine::controlAgainMarks() const { return m_control->againMarks(); }
qreal TrackEngine::controlAgainPos() const { return m_control->againPos(); }
QVariantMap TrackEngine::controlSpot() const { return m_control->spot(); }
bool TrackEngine::controlWindOn() const { return m_control->windOn(); }
int TrackEngine::controlWindBeats() const { return m_control->windBeats(); }
QString TrackEngine::controlWindTo() const { return m_control->windTo(); }
qreal TrackEngine::controlWindPos() const { return m_control->windPos(); }
int TrackEngine::controlBallState() const { return m_control->ballState(); }
void TrackEngine::controlDark(bool down) { m_control->dark(down); }
void TrackEngine::controlAgain() { m_control->again(); }
void TrackEngine::controlTouch(int phase, qreal x, qreal y) { m_control->touch(phase, x, y); }
void TrackEngine::controlThrow(qreal x, qreal y, qreal dx, qreal dy, bool fast) { m_control->throwLight(x, y, dx, dy, fast); }
void TrackEngine::controlWind(bool down) { m_control->wind(down); }
void TrackEngine::controlBall() { m_control->ball(); }
void TrackEngine::controlMidi(const QString &what, bool down)
{
    if (what == QLatin1String("blinder"))        // TRACK_APP_BLINDER_R745
        controlBlinder(4, down);
    else
        m_control->midi(what, down);
}
void TrackEngine::controlKnob(bool vertical, qreal v) { m_control->knob(vertical, v); }

/* TRACK_APP_CONTROL_R712: who holds BLACKOUT down right now. The light does not ask - on is on, off is off, whoever says it -
 * but a landing does: it lets go of a BLACKOUT that stands, never of one under a finger */
void TrackEngine::controlBlackout(bool on, bool held)
{
    // the state he wants, as CROWD: a finger down (true, true), and again once a second while it is there; lifted at once or slid
    // off: it stays (true, false); lifted late, or gone: (false, false)
    const int hand = m_control->hand();
    const qint64 now = m_clock.elapsed();
    if (on && held)
    {
        const bool still = m_r712BoDown.contains(hand) && now - m_r712BoDown.value(hand) <= CONTROL_HAND_MS;
        m_r712BoDown.insert(hand, now);
        if (still)
            return;                              // "still held": it may have been let go of elsewhere, and that stands
    }
    else if (m_r712BoDown.remove(hand) > 0 && on && m_blackout == false)
        return;                                  // it was let go of elsewhere under his finger: it does not come back when he lifts it
    setBlackout(on);
    r712BoHold(hand, on && held);
}

void TrackEngine::r712BoHold(int hand, bool on)
{
    if (on && m_blackout)
        m_r712BoHands.insert(hand);
    else
        m_r712BoHands.remove(hand);
}

void TrackEngine::r712Undark()
{
    // DARK TO THE 1 or WIND UP lands: BLACKOUT lets go. No tap of his: nothing is learned from it (r497TapEdge)
    m_r712Lands = true;
    setBlackout(false);
    m_r712Lands = false;
}

QList<QStringList> TrackEngine::controlMidiTargets()
{
    // the names are the page's own words; 0 a fader, 1 a button, 2 held (TrackManager's MidiFader, MidiButton, MidiHold)
    QList<QStringList> out;
    auto add = [&out](const QString &what, const QString &name, int kind) {
        out << (QStringList() << QStringLiteral("control:") + what << QStringLiteral("CONTROL ") + name << QString::number(kind));
    };
    const QStringList types = soloTypes();
    for (const QString &type : types)
        add(type, type.toUpper(), 2);
    add(QStringLiteral("dark"), QStringLiteral("DARK TO THE 1"), 2);
    add(QStringLiteral("blinder"), QStringLiteral("BLINDER"), 2);                   // TRACK_APP_BLINDER_R745
    add(QStringLiteral("again"), QStringLiteral("AGAIN"), 1);
    add(QStringLiteral("wind"), QStringLiteral("WIND UP"), 2);
    add(QStringLiteral("ball"), QStringLiteral("BALL"), 1);
    add(QStringLiteral("midnight"), QStringLiteral("MIDNIGHT"), 1);                 // TRACK_APP_MIDNIGHT_R717
    add(QStringLiteral("count-in"), QStringLiteral("COUNT TO THE DROP"), 1);
    add(QStringLiteral("on-top"), QStringLiteral("ON TOP"), 1);                     // TRACK_APP_ONTOP_R717
    add(QStringLiteral("white"), QStringLiteral("WHITE"), 2);                       // TRACK_APP_WHITE_R718: a tap, or held
    add(QStringLiteral("wait"), QStringLiteral("WAIT FOR"), 1);
    add(QStringLiteral("the1"), QStringLiteral("ON THE 1"), 1);
    add(QStringLiteral("clear"), QStringLiteral("CLEAR"), 1);
    add(QStringLiteral("throw-away"), QStringLiteral("THROW TO BACK WALL"), 1);
    add(QStringLiteral("throw-back"), QStringLiteral("THROW TO DJ"), 1);
    add(QStringLiteral("throw-left"), QStringLiteral("THROW LEFT"), 1);
    add(QStringLiteral("throw-right"), QStringLiteral("THROW RIGHT"), 1);
    add(QStringLiteral("touch-x"), QStringLiteral("TOUCH LEFT - RIGHT"), 0);
    add(QStringLiteral("touch-y"), QStringLiteral("TOUCH DJ - BACK WALL"), 0);
    add(QStringLiteral("next"), QStringLiteral("NEXT LOOK"), 0);         // TRACK_APP_NEXT_R714
    const QList<QStringList> two = m_control->midiTargets2() + m_control->midiTargets3();            // TRACK_APP_CONTROL2_R713, TRACK_APP_HANDS_R714
    for (const QStringList &t : two)
        add(t.at(0), t.at(1), t.at(2).toInt());
    return out;
}

bool TrackEngine::r711Over() const { return m_control != nullptr && m_control->over(); }
bool TrackEngine::r711Over(quint32 fixture) const { return m_control != nullptr && m_control->over(fixture); }      // TRACK_APP_ONTOP_R717
bool TrackEngine::r711Holds(const QString &group) const { return m_control != nullptr && m_control->holds(group); }
bool TrackEngine::r728Shares(const QString &group) const { return m_control != nullptr && m_control->shares(group); }
void TrackEngine::r728ButHis(Scene *scene, const QString &group)
{
    // TRACK_APP_LASERTOP_R728: an eye picture of the engine's (the arpeggio, the helix) is one scene for all the bars, flashed anew at every
    // step: over his light too, so it stepped aside on all of them, and every bar stood with all its eyes lit as soon as one was his.
    // Now it goes on without his: their values are out of it for this step, and back in it for the next
    if (scene == nullptr)
        return;
    const QList<SceneValue> gone = m_r728ButHis.take(scene->id());
    for (const SceneValue &sv : gone)
        if (scene->checkValue(sv) == false)                  // (not one that has been made anew meanwhile, in another colour)
            scene->setValue(sv);
    const QList<SceneValue> all = r711Holds(group) ? scene->values() : QList<SceneValue>();
    QList<SceneValue> his;
    for (const SceneValue &sv : all)
        if (r711Over(sv.fxi))
            his << sv;
    if (his.isEmpty())
        return;
    for (const SceneValue &sv : std::as_const(his))
        scene->unsetValue(sv.fxi, sv.channel);
    m_r728ButHis.insert(scene->id(), his);
}
void TrackEngine::r728EyesBack()
{
    // ... and a bar he has just left has its eyes of the picture that is up again at once, not with the next step: it would stand
    // whole behind his finger for as long
    const quint32 shown[2] = { m_r509BarsEyeIds.value(m_r509BarsEyeShown, Function::invalidId()), m_r621EyeIds.value(m_r621EyeShown, Function::invalidId()) };
    for (quint32 id : shown)
    {
        Scene *scene = m_r728ButHis.contains(id) && m_doc != nullptr ? qobject_cast<Scene *>(m_doc->function(id)) : nullptr;
        if (scene == nullptr)
            continue;
        QList<SceneValue> still;
        const QList<SceneValue> gone = m_r728ButHis.take(id);
        for (const SceneValue &sv : gone)
        {
            if (r711Over(sv.fxi))
                still << sv;
            else if (scene->checkValue(sv) == false)
                scene->setValue(sv, false, false);
        }
        if (still.isEmpty() == false)
            m_r728ButHis.insert(id, still);
    }
}
qreal TrackEngine::r711Rest(const QString &group) const { return m_control != nullptr ? m_control->rest(group) : 1.0; }
void TrackEngine::r716Dark(const QString &key)
{
    stopSlot(QStringLiteral("col:") + key, true);
    for (int i = 0; i < m_groups.value(key).parts.count(); i++)
        stopSlot(partSlot(key, i), true);
    stopSlot(QStringLiteral("mot:") + key, true);
    stopSlot(QStringLiteral("echo:") + key, true);
}
void TrackEngine::r711Mirrors(const QString &group, quint32 aim) { if (m_control != nullptr) m_control->mirrors(group, aim); }
int TrackEngine::colourMode() const { return m_control != nullptr ? m_control->mode(m_colourMode) : m_colourMode; }
QString TrackEngine::positionMode() const { return m_control != nullptr ? m_control->heads(m_positionMode) : m_positionMode; }
bool TrackEngine::controlWaiting() const { return m_control->waiting(); }
QString TrackEngine::controlWaitFor() const { return m_control->waitFor(); }
QStringList TrackEngine::controlWaitKeys() const { return m_control->waitKeys(); }
int TrackEngine::controlWaitCount() const { return int(m_control->waitKeys().count()); }
bool TrackEngine::controlWaitOnOne() const { return m_control->waitOnOne(); }
void TrackEngine::controlWait() { m_control->wait(); }
void TrackEngine::controlWaitNow() { m_control->waitNow(); }
void TrackEngine::controlWaitClear() { m_control->waitClear(); }
void TrackEngine::controlGiveBack() { m_control->giveBack(); }
bool TrackEngine::controlCaughtEnergy(int percent, int live) { return m_control != nullptr && m_control->caughtEnergy(percent, live); }
int TrackEngine::controlEnergy(int live) const { return m_control != nullptr ? m_control->energy(live) : live; }
bool TrackEngine::controlDue(const QString &state, int beat, int secStart, int *percent, bool *automatic)
{ return m_control->due(state, beat, secStart, percent, automatic); }
bool TrackEngine::r711Caught(const char *call, const QString &text, int number)
{ return m_control != nullptr && m_control->caught(QLatin1String(call), text, number); }
R711Beat::R711Beat(TrackControl *c) : control(c) { if (control != nullptr) control->beatBegins(); }
R711Beat::~R711Beat() { if (control != nullptr) control->beatEnds(); }
