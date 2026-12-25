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
#define CONTROL_LONGEST     8.0          // beats without a 1 (a DJ loop inside the bar): then light back all the same
#define CONTROL_KEEP        8.0          // beats the animation laser's own picture stays up in the dark after a hit

#define CONTROL_HEADS       3            // the heads that go to the finger (two at least, where they reach)
#define CONTROL_REACH       0.55         // ... that hang no further from it than this (room widths)
#define CONTROL_PAN_SPEED   180.0        // degrees a second: no faster than the motors, so that CONTROL knows where they are
#define CONTROL_TILT_SPEED  110.0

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
const qreal roomShape = 560.0 / 896.0;   // the room's width over its depth
const qreal barLong = 0.085;             // a laser bar is this long, of the depth

int kindOf(const QString &type)
{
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

qreal eyeY(qreal bar, int eye) { return bar + (3.5 - eye) / 8.0 * barLong; }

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
}

TrackControl::~TrackControl()
{
    m_timer.stop();
}

/* =====================================================================
 *  The clock
 * ===================================================================== */

qreal TrackControl::within(qint64 now) const
{
    if (e->m_beatMs <= 0.0)
        return 0.0;
    return qBound(0.0, qreal(now - m_startMs) / e->m_beatMs, 0.999);
}

bool TrackControl::stalled(qint64 now) const
{
    return e->m_beatMs <= 0.0 || now - m_startMs > qint64(2.0 * e->m_beatMs);
}

bool TrackControl::quiet() const
{
    return m_state == QLatin1String("break") || m_state == QLatin1String("intro") || m_state == QLatin1String("outro");
}

bool TrackControl::ready() const
{
    // a track plays under the engine's hand and the show is on (as SOLO asks it)
    return e->m_doc != nullptr && e->m_lastState.isEmpty() == false && e->m_fullAuto && e->m_startScene == false
        && e->m_lastStage == 0 && e->m_labActive == false && e->m_slabActive == false && e->m_clabActive == false
        && e->m_testTimer.isActive() == false && e->m_docTimer.isActive() == false;
}

QStringList TrackControl::types(bool tonight) const { return e->r707Types(tonight); }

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
}

quint32 TrackControl::litScene(const Lamp &lamp, const QString &colour, int eyes)
{
    // the lamp in this colour: the group's own colour scene's values for it - never its aim, zoom or speed, not its
    // dimmer - every other colour nought, the shutter open, no strobe, no programme of the lamp's own (r498RushMasks)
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
    if (e->m_position.contains(group) == false)
        return false;                        // nobody has aimed them yet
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
    return under != NoHome && under > (e->m_faderReal < 0.60 ? 0 : CONTROL_UNDER);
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
    return e->m_groupOff.contains(lamp.group) == false;
}

bool TrackControl::soloed(const Lamp &lamp) const
{
    // SOLO is on and this lamp is not in it: what the whole room does (the landing, WIND UP) is not for it. A pad is
    return e->m_r707On && e->m_r707Keys.isEmpty() == false && e->m_r707Keys.contains(lamp.group) == false;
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

void TrackControl::hit(int kind, qreal at, bool loop, int place)
{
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
    m_hits.append(h);
    while (m_hits.count() > 80)
        m_hits.removeFirst();
    if (kind == Laser)
        m_pictureUsed = at;
    if (loop == false)
    {
        Played p;
        p.at = grid(e->m_clock.elapsed()) - (played(e->m_clock.elapsed()) - at);
        p.kind = kind;
        p.place = h.place;
        heard(p);
        listen();
        giveBeat();
    }
    emit e->controlHit(QLatin1String(kindNames[kind]), loop, int((h.longOne ? 2.88 : 0.85) * e->m_beatMs));
}

bool TrackControl::holding(int key) const
{
    // a finger on the page (it says so once a second) or a button of his controller
    return m_buttons.contains(key)
        || (m_fingers.contains(key) && e->m_clock.elapsed() - m_fingers.value(key) <= CONTROL_HAND_MS);
}

bool TrackControl::pressed(int key, bool button)
{
    // "still held" is the same call as the press. What he holds may have ended by itself meanwhile (WIND UP on the drop, a
    // deck that stopped, SHOW OFF): then the finger that is still there says nothing new until it has been lifted. (A
    // controller says it once: always a press)
    const qint64 now = e->m_clock.elapsed();
    const bool still = button == false && m_fingers.contains(key) && now - m_fingers.value(key) <= CONTROL_HAND_MS;
    if (button)
        m_buttons.insert(key);
    else
        m_fingers.insert(key, now);
    return still == false;
}

bool TrackControl::lifted(int key, bool button)
{
    // both hands on one thing, one on the screen and one on the controller: it is let go when the last one leaves
    if (button)
        m_buttons.remove(key);
    else
        m_fingers.remove(key);
    return holding(key) == false;
}

void TrackControl::pad(const QString &type, bool down, bool button)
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
    if (pressed(kind, button) == false || ready() == false || stalled(now) || types(true).contains(type) == false)
        return;                              // "still held", or nothing to play on (a deck that stands still has no beat to give
                                             // the room back on). Held already by the other hand: another hit
    wake();
    const qreal at = played(now);
    Held h;
    h.since = at;
    h.heardMs = now;
    m_held.insert(kind, h);
    // he plays on: the room is not given back between two taps of one run (out and in again it would blink with his hits)
    const qreal gap = at - m_tapAt;
    m_tapAt = at;
    m_tapGap = gap > CONTROL_PLAYS_ON ? 0.0 : qMax(m_tapGap, gap);
    hit(kind, at, false);
    frame();
    if (at - m_padLogged[kind] > 8.0)        // one row for a burst of taps
        log(QStringLiteral("pad:") + type);
    m_padLogged[kind] = at;
    tell(false);
}

