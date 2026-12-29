/*
  Q Light Controller Plus
  trackcontrol3.cpp

  TRACK_APP_HANDS_R714 (Tobias 12-25, the mockup of page 3: "Alt er godkendt"): CONTROL's third page, HANDS, and TWO FINGERS on all
  three. A key is what his finger IS in the room. The plays themselves know nothing of this program: trackplays.h (TWO FINGERS,
  LASER, HARP, ROULETTE, FIRE, SWING) and trackhands2.h (BOUNCE, SPIN) in the frame of trackhands.h, their common rules in
  trackhandset.h. Here they get the room, the clock and his fingers, and what they draw goes on the DMX the way page 1's and 2's
  does: the same layer, the same class, the same frame, the same two scenes a lamp, lent and given back the same way.

    hands      made with CONTROL's scenes (prepare()); before CONTROL is opened nothing of this exists
    compose3   compose(), over the engine's room and what stands, under his pads and throws: the plays' light
    aims3      turns(), a head a play turns: no faster than the motors, little light in a long swing, the zoom with it
    mixScene   a lamp's own live colour: one scene a lamp whose values change under the light (a fire has thousands of colours), a
               bar's eight beams each with a colour of its own
    rise3      LASER tips the bars up, HARP holds them at home; never under it (mirrors2())

  His hand's order: DARK TO THE 1 > a throw > pads, places > these > LIFT, CROWD, a SPOT, ROOF, his line > BLACKOUT > HOLD, SOLO,
  a saved look, the engine. LASER lies on top, but only on the bars.

  What a rig may want turned: here what belongs to the lamps, at the top of trackplays.h / trackball.h / trackspin.h what belongs
  to a play. The log says which one ran when: sig:control:hand:<...>.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <algorithm>
#include <cmath>

#include "trackcontrol.h"
#include "trackengine.h"
#include "trackplays.h"
#include "trackhandset.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "universe.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"
#if __has_include("trackhands2.h")
#include "trackhands2.h"                 // BOUNCE and SPIN
#define CONTROL_HANDS2 1
#else
#define CONTROL_HANDS2 0
#endif
#include "trackpillar.h"                 // TRACK_APP_PILLAR_R717
#if __has_include("trackaim.h")
#include "trackaim.h"
#include "trackbeam.h"
#include "trackhandaim.h"
#include "tracksnake.h"                  // TRACK_APP_SNAKE_R727
#include "trackhophand.h"                // TRACK_APP_HOP_R733
#include "trackthunder.h"                // TRACK_APP_THUNDER_R733
#include "trackpong.h"                   // TRACK_APP_GAMES_R733
#include "trackgames.h"
#define CONTROL_AIMS3 1
#else
#define CONTROL_AIMS3 0
#endif

/* ---- what can be turned ---- */
#define CONTROL_LASER_RISE      16.0     // LASER: the steepest a bar tips up over home, units of its tilt (0.75 degrees each: 12 degrees; the engine's own
                                         // limit is 24, ENGINE_AIM_REACH). The room's height is not known: a beam that is too steep ends on the ceiling
#define CONTROL_LASER_RISE_PACE 30.0     // ... units a second, so that a trembling hand does not shake them
#define CONTROL_HANDS_OPEN      0.70     // the heads on their way home after a play: at least this much light (as after what stood, page 2) ...
#define CONTROL_HANDS_OPEN_BANG 1.0      // ... after FIRE's bang all of it
#define CONTROL_HANDS_GAMMA     2.2      // a colour as on a screen -> as it goes out on the DMX (a lamp's green and blue look much stronger there)
#define CONTROL_HANDS_FINGER_MS 3000     // "still held": the page's (CONTROL_HAND_MS), a phone's, and a knob that says nothing when it stands still
#define CONTROL_HANDS_PHONE_MS  1000
#define CONTROL_HANDS_KNOB_MS   1000
#define CONTROL_HANDS_KNOB_WALL 0.42     // TWO FINGERS on a knob: this far to each side of the room's middle, turned up all the way (room widths)
#define CONTROL_HANDS_KNOB_FIRE 0.60     // FIRE on a fader: the whole way of it is so many room lengths of rubbing

/* the fingers that are no fingers: a controller's */
#define HAND_KNOB_TWO   190              // (100 x HandButton + ...; TWO FINGERS' pair is 90 and 91 on every hand)
#define HAND_KNOB_HARP  193
#define HAND_KNOB_LASER 194

struct TrackControl::Hands
{
    TrackHandSet set;
    TrackHandFrame frame;                // this frame's, a lamp a row (m_lamps' order)
    bool built = false;                  // the stage's lamps are m_lamps'
    bool turned = false;                 // a new section begins with the beat that is about to be drawn
    bool shown = false;                  // `frame` is this frame's
    QHash<int, qint64> heard;            // a finger, and when it last said so
    QHash<int, qreal> rise;              // a bar (its DMX address): how far it is tipped up, 0 .. 1
    struct Mix { quint32 scene = 0xFFFFFFFFu; QString now; bool filled = false; };
    QHash<quint32, Mix> mixes;           // a lamp's own colour, live
    QHash<QString, int> codes;           // "<dmx>|<colour>": what a laser bar calls it
    QHash<QString, qreal> logged;        // a play's name -> when a row was last written of it (beats)
    qreal knobFire = -1.0;
    qint64 ms = -1;
};

namespace
{
const char *const handOrder[] = { "ROULETTE", "FIRE", "BOUNCE", "SWING", "SPIN", "PILLAR", "SNAKE", "HARP", "LASER", "THUNDER", "HOP", "GAMES" };      // the mockup's, PILLAR (R717), SNAKE (R727) and THUNDER (R733)
const qreal beamLong = 0.085;            // a laser bar is this long, of the room's length (trackcontrol.cpp's barLong)

QVariantMap marksMap(const TrackHandMarks &m)
{
    QVariantMap out;
    for (const std::pair<const std::string, double> &v : m.numbers)
        out.insert(QString::fromStdString(v.first), v.second);
    for (const std::pair<const std::string, std::string> &v : m.words)
        out.insert(QString::fromStdString(v.first), QString::fromStdString(v.second));
    for (const std::pair<const std::string, std::vector<double> > &v : m.lists)
    {
        QVariantList list;
        for (double x : v.second)
            list << x;
        out.insert(QString::fromStdString(v.first), list);
    }
    for (const std::pair<const std::string, std::vector<TrackHandMarks> > &v : m.rows)
    {
        QVariantList list;
        for (const TrackHandMarks &x : v.second)
            list << marksMap(x);
        out.insert(QString::fromStdString(v.first), list);
    }
    return out;
}

qreal onScreen(int dmx) { return std::pow(qBound(0, dmx, 255) / 255.0, 1.0 / CONTROL_HANDS_GAMMA); }
int onWire(qreal screen) { return qBound(0, qRound(255.0 * std::pow(qBound(0.0, screen, 1.0), CONTROL_HANDS_GAMMA)), 255); }
}

/* =====================================================================
 *  The room for them, and the clock
 * ===================================================================== */

TrackControl::Hands *TrackControl::hands()
{
    if (m_hands.isNull())
    {
        m_hands.reset(new Hands);
        TrackHandSet &set = m_hands->set;
        set.add(new TrackTwo);
        set.add(new TrackRoulette);
        set.add(new TrackFire);
        set.add(new TrackSwing);
        set.add(new TrackHarp);
        set.add(new TrackLaser);
        set.add(new TrackPillar);                // TRACK_APP_PILLAR_R717
#if CONTROL_HANDS2
        std::vector<TrackHand *> more;
        trackHandsMore(&more);
        for (TrackHand *p : more)
            set.add(p);
#endif
#if CONTROL_AIMS3
        set.add(new TrackSnake);                 // TRACK_APP_SNAKE_R727
        stormMade();                             // TRACK_APP_THUNDER_R733
        set.add(new TrackHopHand);               // TRACK_APP_HOP_R733
        set.add(new TrackPong);                  // TRACK_APP_GAMES_R733
        set.add(new TrackBomb);
        set.add(new TrackDuel);
        set.stage.sees = [this](const TrackHandVec &p) {
            int n = 0;
            for (const TrackHandLamp &l : m_hands->set.stage.lamps)
                n += l.kind == TrackHandLamp::Heads && l.on && l.known && trackAimSees(l.dmx, p.u / TRACK_HAND_WIDE, p.v) ? 1 : 0;
            return n;
        };
        set.stage.seesOne = [](const TrackHandLamp &l, const TrackHandVec &p) {      // TRACK_APP_SHELF_R733
            return l.known == false || trackAimSees(l.dmx, p.u / TRACK_HAND_WIDE, p.v); };
#endif
        // dice of their own: the engine's are never drawn
        set.stage.seed = unsigned(e->m_clock.elapsed() & 0x7FFFFFFF) + 1u;
    }
    return m_hands.data();
}

void TrackControl::rig3()
{
    // another rig, or the show's lamps in other groups
    if (m_hands.isNull())
        return;
    m_hands->set.stop();
    m_hands->set.stage.lamps.clear();
    m_hands->set.stage.beams.clear();
    m_hands->frame.clear();
    m_hands->mixes.clear();
    m_hands->codes.clear();
    m_hands->rise.clear();
    m_hands->heard.clear();
    m_hands->built = m_hands->shown = false;
}

void TrackControl::prepare3()
{
    // prepare(): the scenes are there before his first touch (TWO FINGERS works on page 1 and 2 as well), as the zoom's
    hands();
    for (const Lamp &p : std::as_const(m_lamps))
        if (p.kind != Laser)
            mixMade(p);
}

void TrackControl::clock3(qint64 now)
{
    // the stage as it is now: the beat, what is on, and how the heads stand
    Hands *h = hands();
    TrackHandStage &s = h->set.stage;
    if (h->built == false)
    {
        h->built = true;
        s.lamps.clear();
        s.beams.clear();
        // TRACK_APP_PILLAR_R717: how he himself aims each head at the pillar: CENTER COLUMN's scene (headHoldFunction())
        const Scene *column = nullptr;
        const QString columnName = QString::fromUtf8("S\xc3\xb8jle stop");
        const QList<Function *> all = e->m_doc->functions();
        for (const Function *f : all)
        {
            const Scene *sc = column == nullptr ? qobject_cast<const Scene *>(f) : nullptr;
            if (sc != nullptr && sc->name().startsWith(columnName, Qt::CaseInsensitive))
                column = sc;
        }
        const QList<SceneValue> columnValues = column != nullptr ? column->values() : QList<SceneValue>();
        for (int i = 0; i < m_lamps.count(); i++)
        {
            const Lamp &p = m_lamps.at(i);
            TrackHandLamp l;
            l.kind = p.kind;                     // (the same order: TrackHandLamp::Kind)
            l.dmx = p.dmx;
            l.u = p.x * TRACK_HAND_WIDE;
            l.v = p.kind == Minis ? 0.04 : p.y;
#if CONTROL_AIMS3
            if (p.kind == Heads)
                l.drop = (trackAimHigh(p.dmx) - TRACK_AIM_PERSON) / TRACK_AIM_LONG;       // TRACK_APP_TRUEROOM_R720
#endif
            const Fixture *fxi = p.kind == Heads ? e->m_doc->fixture(p.fixture) : nullptr;
            int aim[4] = { -1, 0, -1, 0 };               // pan, its fine, tilt, its fine
            for (const SceneValue &sv : columnValues)
            {
                const QLCChannel *qch = fxi != nullptr && sv.fxi == p.fixture ? fxi->channel(sv.channel) : nullptr;
                const int k = qch == nullptr ? -1 : qch->preset() == QLCChannel::PositionPan ? 0 : qch->preset() == QLCChannel::PositionPanFine ? 1
                            : qch->preset() == QLCChannel::PositionTilt ? 2 : qch->preset() == QLCChannel::PositionTiltFine ? 3 : -1;
                if (k >= 0)
                    aim[k] = int(sv.value);
            }
            if (aim[0] >= 0 && aim[2] >= 0)
            {
                l.columnPan = 256 * aim[0] + aim[1];
                l.columnTilt = 256 * aim[2] + aim[3];
            }
            s.lamps.push_back(l);
            if (p.kind != Bars)
                continue;
            // a bar's beams go straight across: from the side wall to the shelf where it stands in the way, from the shelf to the wall
            const bool shelf = p.y > 0.352 && p.y < 0.799;
            for (int eye = 0; eye < 8; eye++)
            {
                TrackHandBeam q;
                q.lamp = i;
                q.eye = eye;
                q.v = p.y + (eye - 3.5) / 8.0 * beamLong;            // TRACK_APP_BARENDS_R722
                q.u0 = (p.shelf ? p.x : shelf ? 0.417 : 0.005) * TRACK_HAND_WIDE;
                q.u1 = (p.shelf ? 0.97 : p.x) * TRACK_HAND_WIDE;
                s.beams.push_back(q);
            }
        }
        std::stable_sort(s.beams.begin(), s.beams.end(), [](const TrackHandBeam &a, const TrackHandBeam &c) { return a.v < c.v; });
    }
    s.beat = beatMs() > 0.0 ? beatMs() / 1000.0 : 0.5;
    s.quiet = quiet();
    s.kick = quiet() == false && e->r501KickAt(m_beat, false) != 0;      // TRACK_APP_PILLAR_R717 (-1: nobody has measured it: there is one)
    s.black = e->m_blackout;
    s.top = m_topNow >= 0.5;                     // TRACK_APP_ONTOP_R717
    s.barsPlay = s.top && onStage(Bars) && e->m_blackout == false && starts() == false;                  // TRACK_APP_LASERTOP_R728
    s.still = stalled(now);
    s.end = m_toNext > 0 && m_next.isEmpty() == false ? 4.0 * m_bar + m_inBar + m_toNext : 1e9;
    s.drop = isDropNext() ? s.end : 1e9;         // TRACK_APP_LANDDROP_R726
    stormStage();                                // TRACK_APP_THUNDER_R733
    if (TrackHopHand *hop = static_cast<TrackHopHand *>(m_hands->set.play("HOP")))
        hop->every = e->m_speed < -1 ? 4 : e->m_speed < 0 ? 2 : 1;               // TRACK_APP_HOP_R733: SPEED
    h->set.clock(grid(now), qreal(now) / 1000.0);
    const bool moving = h->set.lives();
    for (int i = 0; i < m_lamps.count() && size_t(i) < s.lamps.size(); i++)
    {
        const Lamp &p = m_lamps.at(i);
        TrackHandLamp &l = s.lamps[size_t(i)];
        l.on = lampOn(p) && full(p.group) == false;
        if (p.kind != Heads)
            continue;
        l.on = l.on && e->r493DiscoHolds(p.fixture) == false && ((m_ball.on || m_ball.homing) && m_ball.heads.contains(p.fixture)) == false;
#if CONTROL_AIMS3
        const TrackAimHead *head = trackAimHead(p.dmx);
        const Turn *t = turnOf(p.fixture);
        l.known = head != nullptr && (m_turns.isEmpty() || t != nullptr);
        double pan = -1.0, tilt = -1.0;
        if (t != nullptr && t->on)
        {
            pan = t->panNow;
            tilt = t->tiltNow;
        }
        else if (t == nullptr || standsAt(*t, &pan, &tilt) == false || moving == false)
            pan = tilt = -1.0;                   // (nobody asks while nothing of it runs)
        l.pan = pan;
        l.tilt = tilt;
        if (head != nullptr && pan >= 0.0)
        {
            double b = 0.0, o = 0.0;
            trackAimLook(*head, pan, tilt, &b, &o);
            l.lean.u = o * std::cos(trackAimRad(b));
            l.lean.v = o * std::sin(trackAimRad(b));
        }
#else
        Q_UNUSED(moving);
#endif
    }
}

void TrackControl::said3()
{
    // what they have to say: a landing, a ring, a row in the log
    TrackHandSet &set = m_hands->set;
    const int land = set.stage.land;
    set.stage.land = TrackHandStage::NoLanding;
    if (land == TrackHandStage::OwnLanding)
    {
        this->land(false, true);                 // his own bang: BLACKOUT does not take it
    }
    else if (land == TrackHandStage::RoomLanding)
        landBack();
    for (size_t i = 0; i < set.stage.rings.size(); i++)
    {
        const TrackHandStage::Ring &r = set.stage.rings.at(i);
        emit e->controlBurst(i < set.burstOf.size() ? QString::fromStdString(set.burstOf.at(i)) : QString(), r.u / TRACK_HAND_WIDE, r.v, qRound(1000.0 * r.seconds));
    }
    set.stage.rings.clear();
    set.burstOf.clear();
    for (const std::string &row : set.stage.logs)
        log(QStringLiteral("hand:") + QString::fromStdString(row));
    set.stage.logs.clear();
}

/* =====================================================================
 *  His hand
 * ===================================================================== */

QStringList TrackControl::handKeys(bool tonight) const
{
    QStringList out;
    if (e->m_doc == nullptr)
        return out;
    TrackControl *self = const_cast<TrackControl *>(this);       // (the lamps' list is made when somebody first asks)
    if (self->lamps() == false)
        return out;
    auto there = [this, tonight](int kind) {
        return std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [this, tonight, kind](const Lamp &p) { return p.kind == kind && (tonight == false || lampOn(p)); }); };
    const bool bars = there(Bars), heads = there(Heads);
    for (const char *name : handOrder)
    {
        const bool more = std::string(name) == "BOUNCE" || std::string(name) == "SPIN", beams = std::string(name) == "HARP" || std::string(name) == "LASER";
        if ((std::string(name) == "SNAKE" || std::string(name) == "THUNDER" || std::string(name) == "HOP" || std::string(name) == "GAMES") && CONTROL_AIMS3 == 0)
            continue;                            // (TRACK_APP_SNAKE_R727: it is made of the heads' aims)
        if ((more == false || CONTROL_HANDS2) && (beams ? bars : heads))
            out << QLatin1String(name);
    }
    return out;
}

QString TrackControl::handKey() const { return m_hands.isNull() ? QString() : QString::fromStdString(m_hands->set.chosen); }

void TrackControl::hopTapped(const QString &key)
{
#if CONTROL_AIMS3
    TrackHopHand *p = static_cast<TrackHopHand *>(m_hands->set.play("HOP"));     // TRACK_APP_HOP_R733
    if (key == QLatin1String("HOP") && m_hands->set.chosen == "HOP" && p != nullptr && p->runs() == false && handBegins(p))
    {
        p->go(m_hands->set.begins(p));
        m_hands->set.said(p);
    }
#else
    Q_UNUSED(key)
#endif
}

void TrackControl::handChoose(const QString &key)
{
    // only the choice: what runs goes on
    if (e->m_doc == nullptr || lamps() == false)
        return;
    hands()->set.choose(key.toStdString());
    if (ready() && m_awake == false)
        prepare();
    if (key == QLatin1String("THUNDER") || key == QLatin1String("HOP"))
    {
        clock3(e->m_clock.elapsed());
        thunderTapped(key);                      // TRACK_APP_THUNDER_R733: (a phone's tap on the key says it this way)
        hopTapped(key);                          // TRACK_APP_HOP_R733
        said3();
        frame();
    }
    tell(false);
}

void TrackControl::handTap(const QString &key)
{
    if (e->m_doc == nullptr || lamps() == false || handKeys(false).contains(key) == false)
        return;
    if (key == QLatin1String("GAMES"))
        return gameOpen(QString());              // TRACK_APP_GAMES_R733: (the page opens a card of its own; here it is only over)
    clock3(e->m_clock.elapsed());
    m_hands->set.tap(key.toStdString());
    thunderTapped(key);                          // TRACK_APP_THUNDER_R733: it needs no finger in the room to begin
    hopTapped(key);                              // TRACK_APP_HOP_R733: nor does this
    said3();
    frame();
    tell(false);
}

bool TrackControl::handBegins(TrackHand *play)
{
    // may it begin? Then the light is lent, and what else had the same lamps under a finger of his lets go of them
    const qint64 now = e->m_clock.elapsed();
    const bool own = play != nullptr && play->ownClock();        // TRACK_APP_GAMES_R733: it asks for no deck
    if (play == nullptr || (own ? gameReady() : ready()) == false || (stalled(now) && play->tool() == false && own == false))
        return false;
    if (handKeys(true).contains(own ? QLatin1String("GAMES") : play->key() ? QLatin1String(play->name()) : QLatin1String("SWING")) == false)
        return false;                            // (TWO FINGERS has no key: the heads, as SWING)
    wake();
    if (m_awake == false)
        return false;
    if (play->tool() == false)
    {
        if (m_touch.on)
        {
            m_touch.on = m_touch.down = false;   // TOUCH, page 2's point: the heads are another play's
            tell(true);
        }
        m_backBeat = m_backOne = m_backAt = -1.0;
        m_land.on = false;
    }
    const QString name = QLatin1String(play->name());
    const qreal at = grid(now);
    if (at - m_hands->logged.value(name, -100.0) > 8.0)          // one row for a burst of touches
        log(QStringLiteral("hand:") + name);
    m_hands->logged.insert(name, at);
    return true;
}

void TrackControl::handFinger(const QString &key, int finger, int phase, qreal x, qreal y)
{
    if (e->m_doc == nullptr || std::isfinite(x) == false || std::isfinite(y) == false || phase < 0 || phase > 3 || lamps() == false)
        return;
    if (key == QLatin1String("GAMES"))
        return gameFinger(100 * m_hand + qBound(0, finger, 89), phase, x, y);            // TRACK_APP_GAMES_R733
    handMoves(key, 100 * m_hand + qBound(0, finger, 89), phase, x, y);
}

void TrackControl::handMoves(const QString &key, int id, int phase, qreal x, qreal y)
{
    const qint64 now = e->m_clock.elapsed();
    Hands *h = hands();
    if (phase == 0)
    {
        TrackHand *play = h->set.play(key.toStdString());
        if (play == nullptr || handBegins(play) == false)
        {
            h->heard.remove(id);
            h->set.finger(std::string(), id, TrackHandSet::Cancel, 0.0, 0.0);        // TRACK_APP_FIX_R716: ... and what it held is let go of
            return;                              // (its moves mean nothing until it is put down again)
        }
        h->heard.insert(id, now);
    }
    else if (h->heard.contains(id) == false)
        return;                                  // a move nobody began, or a finger that has been let go of for him
    clock3(now);
    h->set.stage.ago = lateBeats();              // TRACK_APP_PUSH_R716: a push is as quick as his finger was, however the phone's lines came
    if (phase >= 2)
        h->heard.remove(id);
    else
        h->heard.insert(id, now);
    if (phase == 2 && h->set.from(id, x * TRACK_HAND_WIDE, y) < 0.25)
        h->set.finger(std::string(), id, TrackHandSet::Move, x * TRACK_HAND_WIDE, y);            // (where he let go: the last move may have been a while ago)
    h->set.finger(key.toStdString(), id, phase, x * TRACK_HAND_WIDE, y);
    h->set.stage.ago = 0.0;
    said3();
    frame();
    if (phase != 1)
    {
        tell(true);
        tell(false);
    }
}

void TrackControl::handPath(const QString &key, int finger, const QVariantList &points)
{
    // every place his finger has been since the last word from it, one picture for all of them: LASER leaves no beam out however
    // quick the stroke, and FIRE hears every turn
    const int id = 100 * m_hand + qBound(0, finger, 89), count = int(points.count()) / 2;
    if (e->m_doc == nullptr || count < 1 || m_hands.isNull() || m_hands->heard.contains(id) == false)
        return;
    const qint64 now = e->m_clock.elapsed();
    clock3(now);
    m_hands->heard.insert(id, now);
    m_hands->set.stage.ago = lateBeats();
    for (int i = qMax(0, count - 200); i < count; i++)
        m_hands->set.finger(key.toStdString(), id, TrackHandSet::Move, points.at(2 * i).toDouble() * TRACK_HAND_WIDE, points.at(2 * i + 1).toDouble());
    m_hands->set.stage.ago = 0.0;
    said3();
    frame();
}

void TrackControl::handTwo(int phase, qreal x1, qreal y1, qreal x2, qreal y2)
{
    // TWO FINGERS: both of them in one call. It takes over from what the first one did
    if (e->m_doc == nullptr || std::isfinite(x1) == false || std::isfinite(y1) == false || std::isfinite(x2) == false || std::isfinite(y2) == false
        || phase < 0 || phase > 3 || lamps() == false)
        return;
    const QString two = QStringLiteral("TWO FINGERS");
    const int id = 100 * m_hand + 90;
    if (phase == 0)
    {
        // the pair that came last has the beams
        const QList<int> all = hands()->heard.keys();
        for (int other : all)
            if (other % 100 == 90 || other % 100 == 91)
                handMoves(two, other, 3, 0.0, 0.0);
    }
    if (phase != 2)
    {
        handMoves(two, id, phase, x1, y1);
        handMoves(two, id + 1, phase, x2, y2);
        return;
    }
    // let go: first where they both are, then the letting go
    handMoves(two, id, 1, x1, y1);
    handMoves(two, id + 1, 1, x2, y2);
    handMoves(two, id, 2, -1.0, -1.0);
    handMoves(two, id + 1, 2, -1.0, -1.0);
}

void TrackControl::letGo3()
{
    // letGoHand(): every finger of this hand is off
    if (m_hands.isNull())
        return;
    const QList<int> all = m_hands->heard.keys();
    for (int id : all)
        if (id / 100 == m_hand)
            handMoves(QString(), id, 3, 0.0, 0.0);
}

void TrackControl::touched3()
{
    // TOUCH, page 2's finger, a SPOT, CROWD, LIFT, ROOF: what he touched last has the heads
    if (m_hands.isNull() || m_hands->set.lives() == false)
        return;
    m_hands->set.took();
    said3();
}

bool TrackControl::hand3(const QString &what, bool down)
{
    // a controller's button
    if (what.startsWith(QLatin1String("hand-")) == false)
        return false;
    if (e->m_doc == nullptr || lamps() == false)
        return true;
    const qint64 now = e->m_clock.elapsed();
    TrackHandSet &set = hands()->set;
    clock3(now);
#if CONTROL_HANDS2
    TrackHand *more = set.play(what.contains(QLatin1String("bounce")) ? "BOUNCE" : what.contains(QLatin1String("spin")) ? "SPIN" : "");
    if (more != nullptr)
    {
        if (down && handBegins(more) == false)
            return true;
        if (trackHandsMoreButton(set, what.toStdString(), down))
        {
            said3();
            frame();
            tell(false);
            return true;
        }
    }
#endif
    if (down == false)
        return true;
    if (what == QLatin1String("hand-swing"))
    {
        TrackSwing *p = static_cast<TrackSwing *>(set.play("SWING"));
        if (handBegins(p))
        {
            p->push(set.begins(p));
            set.said(p);
        }
    }
    else if (what == QLatin1String("hand-roulette"))
    {
        TrackRoulette *p = static_cast<TrackRoulette *>(set.play("ROULETTE"));
        if (p->state() == TrackRoulette::Win)
            set.give("ROULETTE");
        else if (p->state() != TrackRoulette::Run && handBegins(p))
        {
            TrackHandStage &s = set.begins(p);
            p->push(s, s.dice() < 0.5 ? 1 : -1, 1.0 + s.dice());
            set.said(p);
        }
    }
    else if (what == QLatin1String("hand-pillar"))
    {
        TrackPillar *p = static_cast<TrackPillar *>(set.play("PILLAR"));         // TRACK_APP_PILLAR_R717
        if (set.state(p) != 0)
            set.give("PILLAR");
        else if (handBegins(p))
        {
            p->heart(set.begins(p));
            set.said(p);
        }
    }
#if CONTROL_AIMS3
    else if (what == QLatin1String("hand-snake"))
    {
        TrackSnake *p = static_cast<TrackSnake *>(set.play("SNAKE"));            // TRACK_APP_SNAKE_R727: it sets out from the middle of the floor
        if (set.state(p) != 0)
            set.give("SNAKE");
        else if (handBegins(p))
        {
            p->go(set.begins(p));
            set.said(p);
        }
    }
    else if (what == QLatin1String("hand-hop"))
    {
        TrackHopHand *p = static_cast<TrackHopHand *>(set.play("HOP"));          // TRACK_APP_HOP_R733
        if (set.state(p) != 0)
            set.give("HOP");
        else if (handBegins(p))
        {
            p->go(set.begins(p));
            set.said(p);
        }
    }
    else if (what == QLatin1String("hand-thunder"))
    {
        TrackThunder *p = static_cast<TrackThunder *>(set.play("THUNDER"));      // TRACK_APP_THUNDER_R733
        if (set.state(p) != 0)
            set.give("THUNDER");
        else if (handBegins(p))
        {
            p->go(set.begins(p));
            set.said(p);
        }
    }
#endif
    else if (what == QLatin1String("hand-games"))              // TRACK_APP_GAMES_R733: PONG, and it is over
        gameOpen(m_game.isEmpty() ? QStringLiteral("PONG") : QString());
    else if (what == QLatin1String("hand-two-go"))
    {
        if (m_hands->heard.contains(HAND_KNOB_TWO))
        {
            handMoves(QString(), HAND_KNOB_TWO, 2, -1.0, -1.0);          // (-1: where they are)
            handMoves(QString(), HAND_KNOB_TWO + 1, 2, -1.0, -1.0);
        }
        else
            set.give("TWO FINGERS");
    }
    said3();
    frame();
    tell(false);
    return true;
}

bool TrackControl::handKnob(const QString &what, qreal v)
{
    // a controller's fader or knob: a finger that never says that it is off
    if (what.startsWith(QLatin1String("hand-")) == false || e->m_doc == nullptr || lamps() == false || ready() == false)
        return false;
    const qint64 now = e->m_clock.elapsed();
    Hands *h = hands();
    v = qBound(0.0, v, 1.0);
    auto run = [&](const QString &key, int id, qreal x, qreal y) { handMoves(key, id, h->heard.contains(id) && h->set.holds(id) ? 1 : 0, x, y); };
    // (TRACK_APP_FIX_R716, holds(): it can not be lifted. What it played has ended by itself: the next turn of it begins anew)
    if (what == QLatin1String("hand-two"))
    {
        const qreal side = CONTROL_HANDS_KNOB_WALL * v;
        const int phase = h->heard.contains(HAND_KNOB_TWO) && h->set.holds(HAND_KNOB_TWO) ? 1 : 0;
        handMoves(QStringLiteral("TWO FINGERS"), HAND_KNOB_TWO, phase, 0.5 - side, 0.5);
        handMoves(QStringLiteral("TWO FINGERS"), HAND_KNOB_TWO + 1, phase, 0.5 + side, 0.5);
    }
    else if (what == QLatin1String("hand-harp"))
        run(QStringLiteral("HARP"), HAND_KNOB_HARP, 0.5, v);
    else if (what == QLatin1String("hand-laser"))
        run(QStringLiteral("LASER"), HAND_KNOB_LASER, 0.5, v);
    else if (what == QLatin1String("hand-pillar-reach"))
    {
        TrackPillar *p = static_cast<TrackPillar *>(h->set.play("PILLAR"));      // TRACK_APP_PILLAR_R717
        clock3(now);
        if (handBegins(p))
        {
            p->pull(v, p->runs() ? h->set.stage : h->set.begins(p));
            h->set.said(p);
            said3();
            frame();
            tell(false);
        }
    }
    else if (what == QLatin1String("hand-fire"))
    {
        TrackFire *p = static_cast<TrackFire *>(h->set.play("FIRE"));
        const qreal way = h->knobFire < 0.0 ? 0.0 : qAbs(v - h->knobFire);
        h->knobFire = v;
        clock3(now);
        if (way > 0.0 && handBegins(p))
        {
            p->pump(way * CONTROL_HANDS_KNOB_FIRE, p->runs() ? h->set.stage : h->set.begins(p));
            h->set.said(p);
            said3();
            frame();
            tell(false);
        }
    }
#if CONTROL_HANDS2
    else
    {
        TrackHand *more = h->set.play(what.contains(QLatin1String("spin")) ? "SPIN" : "");
        clock3(now);
        if (handBegins(more))
        {
            if (trackHandsMoreKnob(h->set, what.toStdString(), v) == false)
                return false;
            said3();
            frame();
            tell(false);
        }
    }
#endif
    return true;
}

QList<QStringList> TrackControl::midiTargets3() const
{
    // { what, the page's word, kind }: 0 a fader, 1 a button
    QList<QStringList> out;
    auto add = [&out](const char *what, const char *name, int kind) { out << (QStringList() << QLatin1String(what) << QLatin1String(name) << QString::number(kind)); };
    const QStringList keys = handKeys(false);
    if (keys.contains(QLatin1String("SWING")))
    {
        add("hand-two", "TWO FINGERS", 0);
        add("hand-two-go", "TWO FINGERS GO", 1);
        add("hand-roulette", "ROULETTE", 1);
        add("hand-fire", "FIRE", 0);
        add("hand-swing", "SWING", 1);
        add("hand-pillar", "PILLAR", 1);         // TRACK_APP_PILLAR_R717
        add("hand-pillar-reach", "PILLAR REACH", 0);
        if (keys.contains(QLatin1String("SNAKE")))
            add("hand-snake", "SNAKE", 1);       // TRACK_APP_SNAKE_R727
        if (keys.contains(QLatin1String("THUNDER")))
            add("hand-thunder", "THUNDER", 1);   // TRACK_APP_THUNDER_R733
        if (keys.contains(QLatin1String("HOP")))
            add("hand-hop", "HOP", 1);           // TRACK_APP_HOP_R733
        if (keys.contains(QLatin1String("GAMES")))
            add("hand-games", "GAMES", 1);       // TRACK_APP_GAMES_R733
#if CONTROL_HANDS2
        const std::vector<TrackHandTarget> &more = trackHandsMoreTargets();
        for (const TrackHandTarget &t : more)
            add(t.what, t.word, t.kind);
#endif
    }
    if (keys.contains(QLatin1String("LASER")))
    {
        add("hand-harp", "HARP", 0);
        add("hand-laser", "LASER BEAMS", 0);
    }
    return out;
}

/* =====================================================================
 *  Giving back, and what the page reads
 * ===================================================================== */

void TrackControl::going3(QVariantList *out) const
{
    // r23/GIVEBACK.md: what goes on, 1 it runs, 2 it waits for the beat it is given back on. LASER is a tool, not something that runs
    if (m_hands.isNull())
        return;
    auto add = [this, out](const char *name) {
        const TrackHand *p = m_hands->set.play(name);
        const int state = m_hands->set.state(p);
        if (state == 0 || (p->key() == false && p->goesOn() == false))
            return;
        QVariantMap m;
        m.insert(QStringLiteral("what"), QLatin1String(name));
        m.insert(QStringLiteral("state"), state);
        if (p->waits() >= 0.0 && state == 1)                 // TRACK_APP_LANDDROP_R726: so many beats to the drop it waits for
            m.insert(QStringLiteral("drop"), qMax(1, int(std::ceil(p->waits() - m_hands->set.stage.b - 0.001))));
        *out << m;
    };
    add("TWO FINGERS");
    for (const char *name : handOrder)
        add(name);
    if (gameRuns())                              // TRACK_APP_GAMES_R733: one key, whichever it is
    {
        QVariantMap m;
        m.insert(QStringLiteral("what"), QStringLiteral("GAMES"));
        m.insert(QStringLiteral("state"), m_hands->set.state(game()));
        *out << m;
    }
}

bool TrackControl::end3(const QString &name)
{
    if (name == QLatin1String("GAMES"))          // TRACK_APP_GAMES_R733
    {
        gameOpen(QString());
        return true;
    }
    if (m_hands.isNull() || m_hands->set.play(name.toStdString()) == nullptr)
        return false;
    clock3(e->m_clock.elapsed());
    m_hands->set.give(name.toStdString());
    said3();
    return true;
}

QString TrackControl::running3() const
{
    if (m_hands.isNull())
        return QString();
    QVariantList all;
    going3(&all);
    const TrackHand *laser = m_hands->set.play("LASER"), *two = m_hands->set.play("TWO FINGERS");
    return all.isEmpty() == false ? all.first().toMap().value(QStringLiteral("what")).toString()
         : two->runs() ? QStringLiteral("TWO FINGERS") : m_hands->set.held(laser) ? QStringLiteral("LASER") : QString();
}

bool TrackControl::runs3() const { return running3().isEmpty() == false; }

bool TrackControl::plays3() const { return m_hands.isNull() == false && (m_hands->set.lives() || m_hands->rise.isEmpty() == false); }

void TrackControl::giveBack3()
{
    // ALL AUTO: over on the 1, as if he had tapped each of them off, and no key chosen
    if (m_hands.isNull())
        return;
    clock3(e->m_clock.elapsed());
    for (const std::unique_ptr<TrackHand> &p : m_hands->set.plays)
        if (m_hands->set.state(p.get()) == 1)
            m_hands->set.give(p->name());
    m_hands->set.choose(std::string());
    said3();
}

void TrackControl::stop3(bool own)
{
    // SHOW OFF, LAST TRACK, ENERGY 0, another track: all of it, at once. A finger that is still down begins nothing before it is lifted
    if (m_hands.isNull())
        return;
    m_hands->set.stop(true, own);                // (TRACK_APP_GAMES_R733)
    m_hands->heard.clear();
    m_hands->rise.clear();
    m_hands->logged.clear();
    m_hands->codes.clear();                      // (what a colour is made of may change before the next time)
    m_hands->turned = m_hands->shown = false;
    m_hands->ms = -1;
}

QString TrackControl::told3() const
{
    if (m_hands.isNull())
        return QString();
    QString now = QStringLiteral("|") + handKey() + QLatin1Char('|') + running3() + QLatin1Char('|');
    QVariantList all;
    going3(&all);
    for (const QVariant &v : std::as_const(all))
        now += v.toMap().value(QStringLiteral("what")).toString() + v.toMap().value(QStringLiteral("state")).toString() + v.toMap().value(QStringLiteral("drop")).toString();
    return now + handKeys(true).join(QLatin1Char('+'));
}

QVariantMap TrackControl::handMarks() const
{
    QVariantMap out;
    if (m_hands.isNull())
        return out;
    TrackHandSet &set = m_hands->set;
    for (const std::unique_ptr<TrackHand> &p : set.plays)
        if ((p->runs() && std::string(p->name()) != "STORM") || (p->lives() && std::string(p->name()) == "HARP"))       // (STORM: the engine's, not his)
        {
            TrackHandMarks m;
            p->marks(set.look(p.get()), &m);
            out.insert(QLatin1String(p->name()), marksMap(m));
        }
    return out;
}

QVariantList TrackControl::handStrings() const
{
    QVariantList out;
    if (e->m_doc == nullptr)
        return out;
    TrackControl *self = const_cast<TrackControl *>(this);
    if (self->lamps() == false || countOf(Bars) == 0)
        return out;
    self->clock3(e->m_clock.elapsed());
    for (const TrackHandBeam &q : m_hands->set.stage.beams)
    {
        QVariantMap m;
        m.insert(QStringLiteral("y"), q.v);
        m.insert(QStringLiteral("x0"), q.u0 / TRACK_HAND_WIDE);
        m.insert(QStringLiteral("x1"), q.u1 / TRACK_HAND_WIDE);
        out << m;
    }
    return out;
}

QVariantList TrackControl::handRing() const
{
    QVariantList out;
    if (e->m_doc == nullptr)
        return out;
    TrackControl *self = const_cast<TrackControl *>(this);
    if (self->lamps() == false)
        return out;
    self->clock3(e->m_clock.elapsed());
    const std::vector<int> round = TrackRoulette::round(m_hands->set.stage);
    for (int i : round)
    {
        QVariantMap m;
        m.insert(QStringLiteral("x"), m_lamps.at(i).x);
        m.insert(QStringLiteral("y"), m_lamps.at(i).y);
        out << m;
    }
    return out;
}

/* =====================================================================
 *  The engine's side: the section, the beat, the frame
 * ===================================================================== */

void TrackControl::top3(bool turned)
{
    if (turned && m_hands.isNull() == false)
        m_hands->turned = true;
}

void TrackControl::beat3()
{
    // the beat is drawn: what falls on it falls here
    stormBeat();                                 // TRACK_APP_THUNDER_R733: the engine's own begins or ends
    if (m_hands.isNull())
        return;
    const bool turned = m_hands->turned;
    m_hands->turned = false;
    if (m_hands->set.lives() == false)
        return;
    clock3(e->m_clock.elapsed());
    if (turned)
    {
        if (m_hands->heard.contains(HAND_KNOB_TWO))
        {
            // a knob is no finger that holds something over the section
            for (int id : { HAND_KNOB_TWO, HAND_KNOB_TWO + 1 })
            {
                m_hands->heard.remove(id);
                m_hands->set.finger(std::string(), id, TrackHandSet::Cancel, 0.0, 0.0);
            }
        }
        const QString before = running3();
        m_hands->set.section(empty());
        if (before.isEmpty() == false && running3() != before)
            log(QStringLiteral("hand:end:section:") + before);
    }
    m_hands->set.tick();
    said3();
}

void TrackControl::frame3(qint64 now)
{
    if (m_hands.isNull())
        return;
    Hands *h = m_hands.data();
    h->shown = false;
    const qreal dt = h->ms < 0 ? 0.01 : qBound(0.0, qreal(now - h->ms) / 1000.0, 0.1);
    h->ms = now;
    if (h->set.lives())
    {
        clock3(now);
        if (h->set.stage.still)
        {
            // the deck stands still: no 1 will come. Only LASER needs none
            const bool was = runs3();
            h->set.stop(false, false);
            if (was)
                tell(false);
        }
        // a finger or a phone that is gone, a knob that stands
        const QList<int> all = h->heard.keys();
        for (int id : all)
        {
            const bool knob = id == HAND_KNOB_HARP || id == HAND_KNOB_LASER;
            const qint64 most = knob ? CONTROL_HANDS_KNOB_MS : id / 100 == HandPhone ? CONTROL_HANDS_PHONE_MS : CONTROL_HANDS_FINGER_MS;
            if (now - h->heard.value(id) <= most || id == HAND_KNOB_TWO || id == HAND_KNOB_TWO + 1)
                continue;
            h->heard.remove(id);
            h->set.finger(std::string(), id, knob ? TrackHandSet::Up : TrackHandSet::Cancel, 0.0, 0.0);
        }
        h->set.tick();
        said3();
    }
    // the bars tip with his finger, and come home when it is off
    const TrackLaser *laser = static_cast<const TrackLaser *>(h->set.play("LASER"));
    for (const Lamp &p : std::as_const(m_lamps))
    {
        if (p.kind != Bars || p.home < 0)
            continue;
        const qreal most = CONTROL_LASER_RISE_PACE * dt / CONTROL_LASER_RISE, at = h->rise.value(p.dmx, 0.0);
        const qreal to = at + qBound(-most, laser->rises(p.y) - at, most);
        if (to > 0.0)
            h->rise.insert(p.dmx, to);
        else
            h->rise.remove(p.dmx);
    }
    gameWatch();                                 // TRACK_APP_GAMES_R733
    if (h->set.lives() == false)
        return;
    // the light of this frame: the heads turn by it (aims3), then it is drawn (compose3)
    const qreal at = played(now), to = grid(now) - at;
    qreal since = -1.0;                          // what lies over them, since when (their clock)
    if (m_dark.on)
        since = m_dark.at + to;
    if (m_wind.on)
        since = qMax(since, m_wind.at + to);
    for (const Wave &w : std::as_const(m_waves))
        if (w.loop == false && at >= w.at && at - w.at < w.beats - 0.01)
            since = qMax(since, w.at + to);
    if (e->m_stutter && e->m_autoDark)
        since = grid(now) + 1.0;                 // STUTTER is his hand too: it chops them, but not what a finger is on
    const bool landing = (m_land.on && m_land.soft == false && at - m_land.at < 0.9995) || (isDrop3() && e->m_blackout == false);
    h->set.light(&h->frame, since, landing);
    h->shown = true;
}

bool TrackControl::hushed3() const { return m_hands.isNull() == false && m_hands->shown && m_hands->set.hushed; }          // TRACK_APP_ONTOP_R717
bool TrackControl::barsTaken3() const { return m_hands.isNull() == false && (m_hands->set.play("LASER")->lives() || m_hands->set.play("HARP")->lives() || gameRuns()); }

bool TrackControl::laserOver3(bool *down) const
{
    // TRACK_APP_LASERTOP_R728: ON TOP is on, and LASER alone has the bars. Did he begin while the engine had nothing on them, he holds the
    // mirrors: then the bars are his, dark, from his last finger to the 1, as without ON TOP (the mirrors go back to the engine there)
    const TrackLaser *laser = m_hands.isNull() ? nullptr : static_cast<const TrackLaser *>(m_hands->set.play("LASER"));
    if (m_topNow <= 0.0 || laser == nullptr || laser->lives() == false || m_hands->set.play("HARP")->lives())
        return false;
    *down = laser->held();
    return laser->over() || laser->held();
}

bool TrackControl::isDrop3() const { return starts() == false && m_state == QLatin1String("drop") && m_beat == m_section; }        // (TRACK_APP_CONTROLSTART_R719)

/* =====================================================================
 *  The light
 * ===================================================================== */

void TrackControl::compose3()
{
    // over the engine's room and what stands in it, under his pads and his throws
    for (Lamp &p : m_lamps)
        p.kept = false;
    if (m_hands.isNull() || m_hands->shown == false || m_hands->frame.size() != size_t(m_lamps.count()))
        return;
    const bool room = m_hands->set.room();
    const qreal seenAt = played(e->m_clock.elapsed());
    if (m_topSeen.count() != m_lamps.count())
        m_topSeen = QVector<qreal>(m_lamps.count(), -1000.0);
    auto thereOf = [this](const Lamp &p) {
        const Turn *t = turnOf(p.fixture);
        return t == nullptr || t->on == false ? (m_turns.isEmpty() ? 1.0 : 0.0) : t->there;
    };
    for (int i = 0; i < m_lamps.count(); i++)
    {
        Lamp &p = m_lamps[i];
        const TrackHandLight &f = m_hands->frame.at(size_t(i));
        qreal l = qBound(0.0, qreal(f.l), 1.0);
        if (p.kind == Heads && l > 0.0 && f.aim != TrackHandLight::NoAim)
        {
            if (f.lit == false)
                l *= thereOf(p);                 // little light in a long swing, full on the spot
            if (f.clear && f.aim == TrackHandLight::Place && sees3(p, f) == false)
                l = 0.0;
        }
        // TRACK_APP_ONTOP_R717: this lamp is his: the play turns it, or has lit it within the last beat (topMine())
        if (f.m <= 0.0 && f.aim != TrackHandLight::NoAim && m_hands->set.stage.lamps.at(size_t(i)).on)
            p.his = true;
        if (l > 0.02)
            m_topSeen[i] = seenAt;
        if (f.m <= 0.0)
        {
            p.m = p.l = 0.0;
            p.kept = p.kind == Bars;             // his, also where no beam is lit: the engine's own flashed programme stays off them
            if (room == false && (p.kind == Bars || p.kind == Laser))
                p.mild = true;                   // the lasers alone: the room plays on, with all it has
        }
        else
            p.m = qMin(p.m, qreal(f.m));
        if (l <= 0.0 || l <= p.l)
            continue;
        p.l = l;
        p.eyes = 0xFF;
        p.white = f.pale || (m_white && f.heat == false && f.l > f.glow + 1e-6);     // TRACK_APP_WHITE_R718 (pale: TRACK_APP_THUNDER_R733)
        paint3(p, f);
    }
}

void TrackControl::paint3(Lamp &p, const TrackHandLight &f)
{
    // the lamp's colour: the group's own scene where it is one of the room's two, else mixed on the lamp's own live scene
    QString room = p.tint.isEmpty() ? m_hues.value(p.group) : p.tint, other = p.tint.isEmpty() ? m_others.value(p.group) : p.tint;
    if (m_topNow >= 0.5 && p.kind != Laser)
        room = other = topColour(p);             // TRACK_APP_ONTOP_R717: the room is lit in the look's colour: his light is not
    const qreal level = e->colourLevel(p.group);
    p.colour = room;
    if (p.kind == Laser)
        return;
    if (p.white)
    {
        // TRACK_APP_WHITE_R718: a bar's beams that are lit; everything else gets its colour last (whites()), and its level with it (colourOut())
        if (p.kind == Bars && std::any_of(f.eyes, f.eyes + 8, [](unsigned char eye) { return eye != TrackBeamOff; }))
        {
            QString eyes;
            for (int eye = 0; eye < 8; eye++)
                eyes += QStringLiteral("%1").arg(f.eyes[eye] != TrackBeamOff ? barCode(p, QStringLiteral("white")) : 0, 2, 16, QLatin1Char('0'));
            p.colour = QStringLiteral("#~") + eyes;
            p.l *= whiteOf(p).level;
        }
        return;
    }
    if (p.kind == Bars)
    {
        QString eyes;
        bool any = false;
        for (int eye = 0; eye < 8; eye++)
        {
            int code = 0;
            switch (f.eyes[eye])
            {
            case TrackBeamOff: break;
            case TrackBeamOther: code = barCode(p, other); break;
            case TrackBeamRed: code = barCode(p, QStringLiteral("red")); break;
            case TrackBeamOrange: code = orangeCode(p); break;       // (TRACK_APP_WHITE_R718)
            case TrackBeamWhite: code = barCode(p, QStringLiteral("white")); break;
#if CONTROL_AIMS3
            case TrackBeamThunder: code = barCode(p, QStringLiteral("blue")); break;     // TRACK_APP_THUNDER_R733
#endif
            case TrackBeamPlayerA: code = barCode(p, gameHue(0)); break;             // TRACK_APP_GAMES_R733
            case TrackBeamPlayerB: code = barCode(p, gameHue(1)); break;
            default: code = barCode(p, room); break;
            }
            any = any || f.eyes[eye] != TrackBeamOff;
            eyes += QStringLiteral("%1").arg(code, 2, 16, QLatin1Char('0'));
        }
        if (any)
        {
            p.colour = QStringLiteral("#~") + eyes;
            p.l *= level;
        }
        return;
    }
    const bool player = f.colour.from == TrackHandColour::PlayerA || f.colour.from == TrackHandColour::PlayerB;      // TRACK_APP_GAMES_R733: (always mixed here: a poured colour leaves it alone)
    const QString name = player ? gameHue(f.colour.from == TrackHandColour::PlayerA ? 0 : 1) : f.colour.from == TrackHandColour::Other ? other : room;
    const qreal white = f.colour.white;
    if (f.colour.from != TrackHandColour::Own && player == false && white < 0.004)
    {
        p.colour = name;
        if (name.startsWith(QLatin1Char('#')) && p.kind != Heads)
            p.l *= level;                        // (TRACK_APP_ONTOP_R717: colourOut() knows only the group's own colours)
        return;
    }
    qreal c[3] = { 0.0, 0.0, 0.0 };
    if (f.colour.from == TrackHandColour::Own)
        for (int k = 0; k < 3; k++)
            c[k] = qreal((f.colour.rgb >> (16 - 8 * k)) & 255u) / 255.0;
    else if (name.startsWith(QLatin1Char('#')))
        for (int k = 0; k < 3; k++)              // (TRACK_APP_ONTOP_R717: the warm white, as it goes out on the DMX)
            c[k] = onScreen(int((name.mid(1).toUInt(nullptr, 16) >> (16 - 8 * k)) & 255u));
    else if (mixOf(p, name, c) == false)
    {
        p.colour = name;                         // a lamp that does not mix
        return;
    }
    QString rgb;
    for (int k = 0; k < 3; k++)
        rgb += QStringLiteral("%1").arg(onWire(c[k] + (1.0 - c[k]) * white), 2, 16, QLatin1Char('0'));
    p.colour = QStringLiteral("#~") + rgb;
    // strobe lamps and Minis stay at their colours' level (only FLASH is brighter); a head comes up as it gets whiter
    if (p.kind != Heads)
        p.l *= level;
    else if (f.colour.from != TrackHandColour::Own)
        p.l *= level + (1.0 - level) * white;
}

bool TrackControl::mixOf(const Lamp &lamp, const QString &colour, qreal *rgb) const
{
    // red, green and blue of the group's own scene for this colour, as on a screen
    const Scene *source = qobject_cast<const Scene *>(e->m_doc->function(e->colourFunction(lamp.group, colour)));
    const Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    if (source == nullptr || fxi == nullptr)
        return false;
    int most = 0;
    const QList<SceneValue> all = source->values();
    for (const SceneValue &sv : all)
    {
        const QLCChannel *qch = sv.fxi == lamp.fixture ? fxi->channel(sv.channel) : nullptr;
        if (qch == nullptr)
            continue;
        const int k = qch->preset() == QLCChannel::IntensityRed ? 0 : qch->preset() == QLCChannel::IntensityGreen ? 1 : qch->preset() == QLCChannel::IntensityBlue ? 2 : -1;
        if (k < 0)
            continue;
        rgb[k] = onScreen(sv.value);
        most = qMax(most, int(sv.value));
    }
    return most > 0;
}

int TrackControl::barCode(const Lamp &lamp, const QString &colour)
{
    // what a laser bar calls this colour (litScene()): the first value on its colour channel or an eye's in the group's own scene
    const QString key = QString::number(lamp.dmx) + QLatin1Char('|') + colour;
    const auto it = m_hands->codes.constFind(key);
    if (it != m_hands->codes.constEnd())
        return it.value();
    int code = 0;
    const Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    const Scene *source = qobject_cast<const Scene *>(e->m_doc->function(e->colourFunction(lamp.group, colour)));
    const QList<SceneValue> all = source != nullptr ? source->values() : QList<SceneValue>();
    for (const SceneValue &sv : all)
    {
        const QLCChannel *qch = fxi != nullptr && sv.fxi == lamp.fixture ? fxi->channel(sv.channel) : nullptr;
        if (code == 0 && sv.value > 0 && qch != nullptr
            && (qch->preset() == QLCChannel::ColorRGBMixer || qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive)))
            code = sv.value;
    }
    if (code == 0 && colour != m_hues.value(lamp.group))
        code = barCode(lamp, m_hues.value(lamp.group));          // it has not that colour: the room's
    if (code != 0)
        m_hands->codes.insert(key, code);
    return code;
}

quint32 TrackControl::mixMade(const Lamp &lamp)
{
    // the lamp's own live scene, filled once: the shutter open, no strobe, no programme, no other colour of the lamp's than the ones
    // mixScene() writes. Never its aim, speed, zoom or dimmer (as litScene())
    Hands::Mix &mix = m_hands->mixes[lamp.fixture];
    const QString name = QStringLiteral("TRACK R714: control mix %1").arg(lamp.dmx);
    const Function *f = e->m_doc->function(mix.scene);
    if (mix.filled && f != nullptr && f->name() == name)
        return mix.scene;
    Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    if (fxi == nullptr)
        return Function::invalidId();
    Scene *scene = e->r497BloomScene(mix.scene, name);
    if (scene == nullptr)
        return Function::invalidId();
    const quint32 dimmer = e->dimmerChannel(fxi);
    for (quint32 ch = 0; ch < fxi->channels(); ch++)
    {
        const QLCChannel *qch = fxi->channel(ch);
        if (qch == nullptr || ch == dimmer)
            continue;
        const QLCChannel::Preset preset = qch->preset();
        if (qch->group() == QLCChannel::Shutter && preset != QLCChannel::ShutterStrobeSlowFast && preset != QLCChannel::ShutterStrobeFastSlow)
        {
            const QList<QLCCapability *> caps = qch->capabilities();
            for (const QLCCapability *cap : caps)
                if (cap != nullptr && cap->preset() == QLCCapability::ShutterOpen)
                {
                    scene->setValue(SceneValue(lamp.fixture, ch, cap->min()));
                    break;
                }
        }
        else if (qch->group() == QLCChannel::Intensity || qch->group() == QLCChannel::Effect || preset == QLCChannel::ShutterStrobeSlowFast
                 || preset == QLCChannel::ShutterStrobeFastSlow || preset == QLCChannel::ColorRGBMixer
                 || qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive)
                 || (qch->group() == QLCChannel::Colour && lamp.kind != Bars))
            scene->setValue(SceneValue(lamp.fixture, ch, 0));
    }
    scene->setBlendMode(Universe::ReplaceBlend);
    mix.scene = scene->id();
    mix.now.clear();
    mix.filled = true;
    return mix.scene;
}

quint32 TrackControl::mixScene(const Lamp &lamp, const QString &colour)
{
    // "#~rrggbb": the lamp in this colour; "#~" and sixteen digits: a bar's eight beams, each its own. The same scene whatever the
    // colour, its values change while it is on (as the aims' do, turns())
    const quint32 id = m_hands.isNull() ? Function::invalidId() : mixMade(lamp);
    Scene *scene = qobject_cast<Scene *>(e->m_doc->function(id));
    Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    if (scene == nullptr || fxi == nullptr)
        return Function::invalidId();
    Hands::Mix &mix = m_hands->mixes[lamp.fixture];
    if (mix.now == colour)
        return id;
    mix.now = colour;
    auto part = [&colour](int k) { return uchar(colour.mid(2 + 2 * k, 2).toUInt(nullptr, 16)); };
    auto put = [scene, &lamp](quint32 ch, uchar v) {
        if (scene->value(lamp.fixture, ch) != v)
            scene->setValue(SceneValue(lamp.fixture, ch, v), false, false);
    };
    if (colour.length() == 8)
    {
        for (quint32 ch = 0; ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch == nullptr)
                continue;
            if (qch->preset() == QLCChannel::IntensityRed)
                put(ch, part(0));
            else if (qch->preset() == QLCChannel::IntensityGreen)
                put(ch, part(1));
            else if (qch->preset() == QLCChannel::IntensityBlue)
                put(ch, part(2));
        }
        return id;
    }
    QList<quint32> eyes;
    quint32 wheel = QLCChannel::invalid();
    for (quint32 ch = 0; ch < fxi->channels(); ch++)
    {
        const QLCChannel *qch = fxi->channel(ch);
        if (qch != nullptr && qch->preset() == QLCChannel::ColorRGBMixer)
            wheel = ch;
        else if (qch != nullptr && qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive))
            eyes << ch;
    }
    if (eyes.count() != 8)
    {
        // another bar, without eyes of its own: the whole of it in the first colour that is lit
        uchar code = 0;
        for (int k = 0; k < 8 && code == 0; k++)
            code = part(k);
        if (wheel != QLCChannel::invalid())
            put(wheel, code);
        return id;
    }
    if (lamp.shelf)
        std::reverse(eyes.begin(), eyes.end());                  // the two on the wine shelf hang turned
    for (int k = 0; k < 8; k++)
        put(eyes.at(k), part(k));
    return id;
}

/* =====================================================================
 *  The heads and the bars' mirrors
 * ===================================================================== */

bool TrackControl::sees3(const Lamp &lamp, const TrackHandLight &light) const
{
#if CONTROL_AIMS3
    // a pillar or the wine shelf in the way: that head stays dark, where any other sees the place (TRACK_APP_SHELF_R733: was two)
    const double x = light.at.u / TRACK_HAND_WIDE, y = light.at.v;
    if (trackAimKnows(lamp.dmx) == false || trackAimSees(lamp.dmx, x, y))
        return true;
    int others = 0;
    for (const Lamp &p : m_lamps)
        others += p.kind == Heads && lampOn(p) && trackAimKnows(p.dmx) && trackAimSees(p.dmx, x, y) ? 1 : 0;
    return others < 1;
#else
    Q_UNUSED(lamp);
    Q_UNUSED(light);
    return true;
#endif
}

void TrackControl::aims3(QSet<int> *chosen)
{
#if CONTROL_AIMS3
    // turns(): a head that a play turns goes where the play has it, whatever stands or loops under it
    if (m_hands.isNull() || m_hands->shown == false || m_hands->frame.size() != size_t(m_lamps.count()))
        return;
    const TrackHand *fire = m_hands->set.play("FIRE"), *pillar = m_hands->set.play("PILLAR"), *snake = m_hands->set.play("SNAKE");
    for (int i = 0; i < m_turns.count(); i++)
    {
        Turn &t = m_turns[i];
        int row = -1;
        for (int k = 0; k < m_lamps.count(); k++)
            if (m_lamps.at(k).fixture == t.fixture)
                row = k;
        if (row < 0 || m_hands->set.stage.lamps.at(size_t(row)).on == false)
            continue;
        const TrackHandLight &f = m_hands->frame.at(size_t(row));
        const TrackAimHead *h = trackAimHead(t.dmx);
        if (f.aim == TrackHandLight::NoAim || h == nullptr)
            continue;
        Aim a;
        double pan = -1.0, tilt = -1.0, way = 0.0;
        if (t.on)
        {
            pan = t.panNow;
            tilt = t.tiltNow;
        }
        else
            standsAt(t, &pan, &tilt);
        if (f.aim == TrackHandLight::Motor)
        {
            a.pan = qBound(0, f.pan, 65535);
            a.tilt = qBound(0, f.tilt, 65535);
        }
        else
        {
            double ax = 0.0, ay = 0.0;
            if (f.aim == TrackHandLight::Place)
            {
                double x = f.at.u / TRACK_HAND_WIDE, y = f.at.v;
                trackAimIn(&x, &y);
                trackSeenOff(&x, &y);        // TRACK_APP_SHELF_R733: his finger on the shelf: its nearer side
                ax = x - h->x - h->dx;
                ay = (y - h->y - h->dy) * TRACK_AIM_ASPECT;
            }
            else
            {
                const TrackHandVec off = trackHandOff(f.at, trackAimDeep(*h));       // (room widths off the lamp)
                ax = off.u;
                ay = off.v;
            }
            way = std::hypot(ax, ay);
            if (trackHandAimOff(t.dmx, ax, ay, pan, tilt, &a.pan, &a.tilt) == false)
                continue;
        }
        a.quick = qBound(1.0, f.quick, 200.0);
        a.zoom = f.pool > 0.0 ? trackBeamFor(f.way >= 0.0 ? f.way : qMin(way, 1.5), h->high, f.pool) : -1.0;
        t.open = (fire != nullptr && fire->lives()) || (pillar != nullptr && pillar->lives()) || (snake != nullptr && snake->lives()) ? CONTROL_HANDS_OPEN_BANG : stormy() ? 0.0 : CONTROL_HANDS_OPEN;      // (stormy: TRACK_APP_THUNDER_R733: little light on the way home)
        m_aims.insert(i, a);
        m_atFinger.remove(t.fixture);
        chosen->insert(i);
    }
#else
    Q_UNUSED(chosen);
#endif
}

bool TrackControl::bars3() const
{
    // LASER and HARP play with the beams themselves: CONTROL holds the mirrors, at home and up from there
    if (m_hands.isNull())
        return false;
    const TrackHandStage &s = m_hands->set.stage;
    if (stormBars())
        return true;                             // TRACK_APP_THUNDER_R733
    if (game() != nullptr && game()->holds(s))
        return true;                             // TRACK_APP_GAMES_R733: at home, never moved, while they play
    return static_cast<const TrackLaser *>(m_hands->set.play("LASER"))->holds(s)
        || static_cast<const TrackHarp *>(m_hands->set.play("HARP"))->holds(s);
}

qreal TrackControl::rise3(int dmx) const
{
    // units over home
    return m_hands.isNull() ? 0.0 : CONTROL_LASER_RISE * trackHandSoft(m_hands->rise.value(dmx, 0.0), 0.2);
}

/* =====================================================================
 *  TrackEngine's side of it: what the page, the phone and a controller call
 * ===================================================================== */

QStringList TrackEngine::controlKeys() const { return m_control->handKeys(false); }
QStringList TrackEngine::controlKeysOn() const { return m_control->handKeys(true); }
QString TrackEngine::controlKey() const { return m_control->handKey(); }
QVariantMap TrackEngine::controlHands() const { return m_control->handMarks(); }
QVariantList TrackEngine::controlStrings() const { return m_control->handStrings(); }
QVariantList TrackEngine::controlRing() const { return m_control->handRing(); }
void TrackEngine::controlKeyTap(const QString &key) { m_control->handTap(key); }
void TrackEngine::controlChoose(const QString &key) { m_control->handChoose(key); }
void TrackEngine::controlFinger(const QString &key, int finger, int phase, qreal x, qreal y) { m_control->handFinger(key, finger, phase, x, y); }
void TrackEngine::controlFingerPath(const QString &key, int finger, const QVariantList &points) { m_control->handPath(key, finger, points); }
void TrackEngine::controlTwo(int phase, qreal x1, qreal y1, qreal x2, qreal y2) { m_control->handTwo(phase, x1, y1, x2, y2); }
bool TrackEngine::controlHandKnob(const QString &what, qreal v) { return m_control->handKnob(what, v); }

#include "trackcontrolstorm.h"            // TRACK_APP_THUNDER_R733
#include "trackcontrolgames.h"           // TRACK_APP_GAMES_R733
