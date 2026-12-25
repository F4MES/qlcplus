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
}

bool TrackControl::busy() const { return m_held.isEmpty() == false || (m_touch.on && m_touch.down); }

bool TrackControl::resting() const { return busy() || m_backBeat >= 0.0 || m_backOne >= 0.0 || m_backAt >= 0.0; }

void TrackControl::land(bool outwards)
{
    // the landing: the whole room once - from everywhere, or out from the DJ
    m_land.on = true;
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
            m_dark.held = false;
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
    m_land.on = false;
    frame();
    log(QStringLiteral("dark"));
    tell(false);
}

int TrackControl::darkBeats() const
{
    if (m_dark.on == false)
        return 0;
    const qint64 now = e->m_clock.elapsed();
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
        return (p.what == 0 ? p.kind : 9) * 1000 + int(std::floor(f * len * 4 + 0.5)) % (len * 4);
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
                hit(p.kind, at - (to - t), true, p.place);
            else if (p.what == 2)
                wave(p.x, p.y, p.dx, p.dy, p.fast, true);
            else
            {
                m_ghost.on = true;
                m_ghost.x = p.x;
                m_ghost.y = p.y;
                m_ghost.till = at + 0.6;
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
                                                  : QString(QLatin1String(kindNames[p.kind])));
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
        m_touch.x = x;
        m_touch.y = y;
        m_touch.wrote = -1.0;
        m_touch.heardMs = now;
        frame();
        log(QStringLiteral("touch"));
        tell(true);
        tell(false);
        return;
    }
    if (m_touch.on == false || m_touch.down == false)
        return;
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
    if (kindOf(what) >= 0)
        pad(what, down, true);
    else if (what == QLatin1String("dark"))
        dark(down, true);
    else if (what == QLatin1String("wind"))
        wind(down, true);
    else if (down == false)
        return;
    else if (what == QLatin1String("again"))
        again();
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

void TrackControl::wave(qreal x, qreal y, qreal dx, qreal dy, bool fast, bool loop)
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
    m_waves.append(w);
    while (m_waves.count() > 12)
        m_waves.removeFirst();
    if (loop == false)
    {
        Played p;
        p.at = grid(e->m_clock.elapsed());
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
    emit e->controlWave(x, y, x + w.dx * w.len / roomShape, y + w.dy * w.len, int(w.beats * e->m_beatMs), loop);
}

QVariantMap TrackControl::spot() const
{
    QVariantMap m;
    if (m_touch.on || m_ghost.on)
    {
        m.insert(QStringLiteral("x"), m_touch.on ? m_touch.x : m_ghost.x);
        m.insert(QStringLiteral("y"), m_touch.on ? m_touch.y : m_ghost.y);
        m.insert(QStringLiteral("down"), m_touch.on && m_touch.down);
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
    // which of them: the nearest that can see the place; those that are on their way already have a start on the others
    QList<QPair<double, int> > close;
    for (int i = 0; spot && i < m_turns.count(); i++)
    {
        const Turn &t = m_turns.at(i);
        bool usable = trackAimSees(t.dmx, x, y) && e->r493DiscoHolds(t.fixture) == false
                   && ((m_ball.on || m_ball.homing) && m_ball.heads.contains(t.fixture)) == false;
        for (const Lamp &lamp : std::as_const(m_lamps))
            if (lamp.fixture == t.fixture && (lampOn(lamp) == false || e->heldFull(lamp.group)))
                usable = false;
        if (usable)
            close << qMakePair(trackAimAway(t.dmx, x, y) - (t.on ? 0.10 : 0.0), i);
    }
    std::sort(close.begin(), close.end());
    QSet<int> chosen;
    for (int k = 0; k < close.count() && k < CONTROL_HEADS; k++)
        if (k < 2 || close.at(k).first <= CONTROL_REACH)
            chosen.insert(close.at(k).second);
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
                    if (t.homeOff > 12.0)
                        way = qint64(1000.0 * qMax(qAbs(pan - t.panNow) / 65536.0 * TRACK_AIM_PAN / CONTROL_PAN_SPEED,
                                                   qAbs(tilt - t.tiltNow) / 65536.0 * TRACK_AIM_TILT / CONTROL_TILT_SPEED));
                }
                t.homeFrom = t.homeMs;
                t.homeTill = t.homeMs + qMin(qint64(1600), way);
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
            t.homeTill = 0;
            changed = true;
        }
        int pan16 = 0, tilt16 = 0;
        if (trackAimAt(t.dmx, x, y, &pan16, &tilt16, int(t.panNow), int(t.tiltNow)) == false)
            continue;
        const double panMost = CONTROL_PAN_SPEED / TRACK_AIM_PAN * 65536.0 * dt, tiltMost = CONTROL_TILT_SPEED / TRACK_AIM_TILT * 65536.0 * dt;
        const double part = 1.0 - std::exp(-7.0 * dt);           // it brakes into the spot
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
    }
    if (changed)
        turnTell();
#else
    Q_UNUSED(now);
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
        t.homeTill = 0;
    }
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
    if (ready() == false || m_next.isEmpty())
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
    if (turned == false)
        return;
    // a new section: the loop and the ball are over, WIND UP lets go on the drop it was wound up to
    m_secBar = -1;                           // (set when the beat is drawn)
    if (m_loopL > 0)
    {
        m_loopL = m_candL = 0;
        m_loop.clear();
        m_cand.clear();
        m_heard.clear();
        m_loopKinds.clear();
        m_ghost.on = false;
        m_logs << QStringLiteral("again-end:section");
    }
    if (m_ball.on)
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
    m_startMs = e->m_beatStartMs;
    m_hueMs = -1000;                         // the beat may have brought another colour
    if (beatInBar <= m_inBar)
        m_bar++;
    m_inBar = beatInBar;
    if (m_secBar < 0)
        m_secBar = m_bar;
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
    // (tapped in the last half beat before a drop: the drop itself, whoever knew that it was coming)
    const bool intoDrop = one && m_secBar == m_bar && m_state == QLatin1String("drop") && at - m_dark.at < 0.5;
    if (m_dark.on && (intoDrop || (m_dark.held == false && ((one && at - m_dark.at >= 0.5) || at - m_dark.at >= CONTROL_LONGEST + 4.0))))
    {
        m_dark.on = m_dark.held = m_dark.drop = false;
        land(false);
    }
    if (m_wind.on)
    {
        const qreal past = at - (m_wind.at + m_wind.beats);
        const bool drop = m_wind.let < -1.5;
        const bool let = m_wind.held == false && m_wind.let >= 0.0 && at - m_wind.let >= 0.3;
        const bool late = m_wind.drop ? past >= CONTROL_LATE - 0.01 : past >= -0.01;
        if (drop || (one && (let || late)) || at - m_wind.at > m_wind.beats + 12.0)
        {
            m_wind.on = m_wind.held = false;
            land(drop == false);             // a drop: the whole room on the kick. A 1: out from the DJ
        }
    }
    if (m_land.on && at - m_land.at > 4.0)
        m_land.on = false;
    if (m_ball.on)
    {
        const qreal need = qMax(3.1, 1600.0 / qMax(200.0, e->m_beatMs));
        if (m_ball.lit == false && (one || at - m_ball.at > need + CONTROL_LONGEST) && at - m_ball.at >= need)
            m_ball.lit = true;
        else if (m_ball.leaving && ((one && at - m_ball.since >= 0.25) || at - m_ball.since > CONTROL_LONGEST))
            ballOff(false);
    }
    // the engine has the room again
    if (isDrop(m_state) && m_beat == m_section)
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
            const bool other = (h.kind == Laser && onStage(Bars)) || (h.kind == Bars && onStage(Laser));
            if (h.at < at - 0.3 && m_loopL <= 0 && (h.longOne == false || other))
                m_hits.removeAt(i);
        }
    }
    frame();
    tell(false);
}

void TrackControl::stop(const QString &why)
{
    const bool was = runs() || busy();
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
        log(QStringLiteral("end:") + why);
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

