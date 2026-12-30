/*
  Q Light Controller Plus - TRACK
  trackshows.h

  Eleven programmes for the seven moving heads (TRACK_APP_HEADSHOWS_R729).

  Tobias 12-28, with the heads' aims right at last: "Nu hvor du har de praecise sigter, kan du saa ikke lave nogle flere programmer til
  movingheads? Evt lav dem visuelt saa jeg kan godkende", and on the page of twelve: "Ja: A, B, C, E, F, G, H, I, J, K, L. Hoppet (L)
  maa gerne komme lidt oftere, det ser moeg sejt ud naar de skiftes til at blinke mens de staar stille med en skarp straale".

    one      all seven beams meet in one spot that goes slowly from the DJ down through the room and home
    ball     his three ball lamps on the disco ball, the other four draw slow rings on the floor
    horizon  the beams nearly level over people's heads, from wall to wall
    ring     seven spots in a ring that turns half way round and back, and breathes
    snake    the spots follow each other through the whole room
    two      two teams, a spot each; they go round each other and meet on the 1
    line     seven spots on a straight line across the floor, from the DJ to the back and home
    march    a build: the line goes a step nearer to the DJ on every bar; on the drop it springs out into a ring
    flower   all on the pillar, out over the floor like a flower, and back
    prop     the line turns about the middle of the floor
    climb    TRACK_APP_CLIMB_R731, a build: all seven on the pillar, a little under his CENTER COLUMN aim, and up it in steps that come closer and
             closer; the top on the drop, where it bursts out over the floor and goes on as the flower: one course
    orbit    TRACK_APP_BALL_R733, a build: three lamps on the disco ball, and the light goes round it, quicker and quicker (trackballrun.h)
    round    TRACK_APP_ROUND_R740, a build: all seven on the pillar, one lit at a time, round it quicker and quicker; roundsoft: the same with nobody
             out (trackpillarrun.h). On the drop both open as the climb does
    hop      two teams on a spot each; by turns one of them hops to a new place in the dark while the other one shines

    blink    TRACK_APP_HOP_R733: the hop on every kick: two or three teams, the next one lit on each, the others on their way to a new place in the
             dark. It has a state (trackhop.h), so trackheads.cpp asks that, and here it has no places

    net      TRACK_APP_NET_R733: the laser bars' beams lie across the room, the heads' along it, over everybody: seven slow beams under the ceiling

  Here is only WHERE each head looks at a moment, and how much of the light the engine gives it that it may show: never more. When they
  play, how fast and how big is the engine's (trackengine.cpp, r729...), and trackheads.cpp turns the heads.

  Places are METRES: x from the left wall, y from the DJ's wall, z over the floor: the height at which the beam meets its place (a person's,
  2.4 for the horizon, the ball's). Time is the picture's own beats: a round is 32 of them (flower 8, hop 16), at 1:1 what he saw. Plain
  C++, no Qt, no state.
*/

#ifndef TRACKSHOWS_H
#define TRACKSHOWS_H


#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "trackballrun.h"                // TRACK_APP_BALL_R733
#include "trackfigures.h"
#include "trackpillarrun.h"              // TRACK_APP_ROUND_R740
#include "trackparty.h"                  // TRACK_APP_PARTY_R731: where in the room their middle is
#include "trackshowseen.h"               // TRACK_APP_SHELF_R733: past the wine shelf and the pillars

#define TRACK_SHOW_TURN   6.283185307179586
#define TRACK_SHOW_X      7.1        // the middle of the free floor, metres
#define TRACK_SHOW_Y      6.2
#define TRACK_SHOW_KEEPS  0.35       // a beam so near its place has all its light ...
#define TRACK_SHOW_OUT    0.80       // ... so far beside it none
#define TRACK_SHOW_LANDS  32.0       // march: the drop is at this beat of its own
#define TRACK_SHOW_LOW    1.7        // climb: metres up the pillar, in its middle (0.2 more on its side: over people's heads). His own aim at it: 2.3
#define TRACK_SHOW_TOP    3.0
#define TRACK_SHOW_OPENS  2.2        // beats of a burst out on the drop
#define TRACK_SHOW_WHIPS  400.0      // flower: so many degrees of turning are as dear as a place that is never seen
#define TRACK_SHOW_END    530.0      // degrees of pan: as far as a picture may go (the other way: 10)

struct TrackShowPlace
{
    double x, y, z;
    double light;                    // 0 .. 1 of what the engine gives the head
};

struct TrackShow
{
    enum Id { None = 0, One, Ball, Horizon, Ring, Snake, Two, Line, March, Flower, Prop, Hop, Climb, Blink, Orbit, Net, Columns, Round, RoundSoft, Count };
    int id = None;
    int who[TRACK_FIG_HEADS] = { 0, 1, 2, 3, 4, 5, 6 };      // which of the seven places each head has (trackShowShare())
    int spot = TrackParty::Middle;   // TRACK_APP_PARTY_R731: where in the room it stands (trackShowParty())
    TrackOrbit orbit;                // TRACK_APP_BALL_R733
    TrackPillarRun round;            // TRACK_APP_ROUND_R740
    double way = 1.0;                // how much of its way it goes: smaller at low ENERGY, the picture as wide as ever
    TrackShowSeen seen;              // TRACK_APP_SHELF_R733: the heads that do not see their place (trackShowSees())
};

#include "trackcolumns.h"                // TRACK_APP_LIFT_R739

inline const char *trackShowName(int id)
{
    static const char *const names[TrackShow::Count] = { "", "one", "ball", "horizon", "ring", "snake", "two", "line", "march", "flower", "prop", "hop", "climb", "blink", "orbit", "net", "columns", "round", "roundsoft" };
    return id > TrackShow::None && id < TrackShow::Count ? names[id] : "";
}
inline int trackShowOf(const char *name)
{
    for (int id = 1; id < TrackShow::Count; id++)
        if (std::strcmp(name, trackShowName(id)) == 0)
            return id;
    return TrackShow::None;
}

/** TRACK_APP_ROUND_R740: the light goes round the pillar; ... and every build on it: they open into the flower */
inline bool trackShowRounds(int id) { return id == TrackShow::Round || id == TrackShow::RoundSoft; }
inline bool trackShowPillar(int id) { return id == TrackShow::Climb || trackShowRounds(id); }

/** One that goes to a drop: a build's */
inline bool trackShowLands(int id) { return id == TrackShow::March || trackShowPillar(id) || id == TrackShow::Orbit; }

/** TRACK_APP_PARTY_R731: the pictures that have a place by the DJ and one at the back as well: where, and how much of their size is left there. False:
 *  it stands where it always did */
inline bool trackShowParty(int id, int spot, TrackPartyFrame *f)
{
    static const struct { int id; TrackPartyFrame dj, back; } table[] = {
        { TrackShow::Ring,   { 7.30, 6.20, 6.60, 3.60, 0.90, 0.60 }, { 7.30, 6.20, 7.00, 8.60, 1.00, 0.70 } },
        { TrackShow::Snake,  { 7.00, 6.30, 7.20, 3.40, 0.70, 0.50 }, { 7.00, 6.30, 7.00, 8.60, 0.70, 0.65 } },
        { TrackShow::Two,    { 7.10, 6.20, 6.80, 3.60, 0.80, 0.70 }, { 7.10, 6.20, 7.00, 8.60, 0.90, 0.75 } },
        { TrackShow::Line,   { 7.79, 6.30, 6.80, 3.60, 1.00, 0.60 }, { 7.79, 6.30, 7.80, 8.60, 1.00, 0.65 } },
        { TrackShow::Flower, { 6.90, 5.90, 6.40, 3.80, 0.90, 0.80 }, { 6.90, 5.90, 7.60, 7.80, 1.00, 0.75 } },
        { TrackShow::Climb,  { 6.90, 5.90, 6.40, 3.80, 0.90, 0.80 }, { 6.90, 5.90, 7.60, 7.80, 1.00, 0.75 } },     // (the flower's: it becomes it)
        { TrackShow::Prop,   { 7.10, 6.20, 6.80, 3.60, 1.00, 0.60 }, { 7.10, 6.20, 7.40, 8.60, 1.00, 0.70 } },
        { TrackShow::Hop,    { 7.40, 6.50, 6.60, 3.60, 1.00, 0.65 }, { 7.40, 6.50, 7.00, 8.60, 1.00, 0.70 } } };
    for (const auto &row : table)
    {
        if (row.id != (trackShowRounds(id) ? int(TrackShow::Climb) : id))
            continue;
        if (spot != TrackParty::Middle && f != nullptr)
            *f = spot == TrackParty::Dj ? row.dj : row.back;
        return true;
    }
    return false;
}

/** How far up the pillar the climb is at its beat `b`, 0 .. 1: a step on every bar, from half way on every half bar, in the last two bars on every
 *  beat - fifteen of them, the last on the last beat before the drop */
inline double trackShowClimbed(double b)
{
    b = trackFigBound(0.0, b, TRACK_SHOW_LANDS - 0.001);
    const double each = b < 16.0 ? 4.0 : b < 24.0 ? 2.0 : 1.0, first = b < 16.0 ? 0.0 : b < 24.0 ? 16.0 : 24.0, steps = b < 16.0 ? 0.0 : b < 24.0 ? 4.0 : 8.0;
    const double n = std::floor((b - first) / each), done = steps + n;          // (at 0 none yet: it stands at the foot for a bar)
    return done < 0.5 ? 0.0 : (done - 1.0 + trackFigSmooth(((b - first) / each - n) / 0.45)) / 15.0;
}

/** A round, in the picture's own beats */
inline double trackShowRound(int id) { return id == TrackShow::Flower ? 8.0 : (id == TrackShow::Hop ? 16.0 : 32.0); }

inline double trackShowSoft(double u) { return trackFigSmooth(u); }
inline double trackShowMix(double a, double b, double u) { return a + (b - a) * u; }

/** TRACK_APP_BALL_R733: the disco ball */
inline TrackShowPlace trackShowBall(double light)
{
    return TrackShowPlace{ trackAimRoom().ballX * TRACK_AIM_WIDE, trackAimRoom().ballY * TRACK_AIM_LONG, trackAimRoom().ballHigh, light };
}

/** The flower's petal `k`, open: metres */
inline void trackShowPetal(const TrackShow &s, int k, double *x, double *y)
{
    const double q = k / 7.0 * TRACK_SHOW_TURN;
    TrackPartyFrame f;
    *x = 6.9 + 2.4 * std::cos(q);
    *y = 5.9 + 3.3 * std::sin(q);
    if (s.spot != TrackParty::Middle && trackShowParty(TrackShow::Flower, s.spot, &f))
        trackPartyMove(f, x, y);
}

/** Which place of the hop's round a team is on (`team` 1: the first four), and whether it is on its way there in the dark */
inline int trackShowHop(int team, double b, bool *goes)
{
    const double e = b + (team == 1 ? 0.0 : 2.0), bar = std::floor(e / 4.0), u = e - 4.0 * bar;
    *goes = u >= 3.0;
    const int n = int(bar) * 2 + (team == 1 ? 0 : 1) + (*goes ? 2 : 0);
    return ((n % 8) + 8) % 8;
}

/** Where head `i` (from the left: 132 96 41 23 59 179 1) looks at the picture's beat `b`, the picture in the middle of the room */
inline TrackShowPlace trackShowMiddle(const TrackShow &s, int i, double b)
{
    const double person = TRACK_AIM_PERSON, turn = TRACK_SHOW_TURN, X = TRACK_SHOW_X, Y = TRACK_SHOW_Y;
    const double w = s.way;
    const int k = i >= 0 && i < TRACK_FIG_HEADS ? s.who[i] : 0;
    if (trackShowLands(s.id) == false)
        b -= trackShowRound(s.id) * std::floor(b / trackShowRound(s.id));
    const double a = b / 32.0 * turn;
    switch (s.id)
    {
    case TrackShow::One:
        return TrackShowPlace{ 6.95 + 0.55 * w * std::sin(2.0 * a), 6.4 - 4.0 * w * std::cos(a), person, 1.0 };
    case TrackShow::Ball:
    {
        if (i == 0 || i == 3 || i == 4)      // 132, 23 and 59: his
            return TrackShowPlace{ trackAimRoom().ballX * TRACK_AIM_WIDE, trackAimRoom().ballY * TRACK_AIM_LONG, trackAimRoom().ballHigh, 1.0 };
        const int m = i == 1 ? 0 : (i == 2 ? 1 : (i == 5 ? 2 : 3));
        static const double q[4][2] = { { 5.7, 9.2 }, { 6.4, 5.0 }, { 9.6, 7.6 }, { 7.0, 11.0 } };
        const double at = (b / 32.0 + m / 4.0) * turn, r = 0.6 + 0.4 * w;
        return TrackShowPlace{ q[m][0] + 1.0 * r * std::cos(at), q[m][1] + 1.2 * r * std::sin(at), person, 0.55 };
    }
    case TrackShow::Horizon:
    {
        static const double y[7] = { 3.0, 9.6, 12.6, 1.4, 5.2, 8.6, 12.0 };
        const double go = 1.6 * w * std::sin(a + k * 0.5);
        return TrackShowPlace{ k < 4 ? TRACK_AIM_WIDE : 0.0, y[k] + go * (k < 4 ? 1.0 : -1.0), 2.4, 1.0 };
    }
    case TrackShow::Net:                 // TRACK_APP_NET_R733
    {
        // which wall (0 the DJ's, 1 the back one, 2 the right one), the middle of its way along it, and how far to each side: past the wine shelf where
        // it hangs, past the pillars, never lower than 2.4 m (as the horizon)
        static const struct { int wall; double mid, side, z; } way[7] = {
            { 2, 2.4, 1.4, 2.45 },       // 132: over the front
            { 0, 2.8, 1.3, 2.60 },       // 96
            { 0, 7.6, 1.6, 2.60 },       // 41
            { 2, 8.8, 1.0, 2.45 },       // 23: down the room to the right
            { 1, 6.6, 0.7, 2.45 },       // 59
            { 1, 6.2, 0.6, 2.45 },       // 179
            { 0, 5.9, 1.9, 2.60 } };     // 1
        const auto &l = way[i >= 0 && i < TRACK_FIG_HEADS ? i : 0];
        const double at = l.mid + l.side * (0.4 + 0.6 * w) * std::sin(a + 0.9 * i), z = l.z + 0.12 * (1.0 - std::cos(2.0 * a + i));
        return l.wall == 2 ? TrackShowPlace{ TRACK_AIM_WIDE, at, z, 1.0 } : TrackShowPlace{ at, l.wall == 0 ? 0.0 : TRACK_AIM_LONG, z, 1.0 };
    }
    case TrackShow::Ring:
    {
        const double at = (k / 7.0 + 0.25 * w * std::sin(a)) * turn, r = 2.5 + 0.45 * w * std::cos(2.0 * a);
        return TrackShowPlace{ X + 0.2 + r * std::cos(at), Y + r * 1.35 * std::sin(at), person, 1.0 };
    }
    case TrackShow::Snake:
    {
        const double at = a - k * (s.spot == TrackParty::Middle ? 0.045 : 0.055) * turn, g = 0.4 + 0.6 * w;      // (R731: a shorter way, as long a snake)
        return TrackShowPlace{ 7.0 + 1.9 * g * std::sin(2.0 * at), 6.3 - 4.1 * g * std::cos(at), person, k == 0 ? 1.0 : 0.85 };
    }
    case TrackShow::Two:
    {
        const double side = k < 4 ? 1.0 : -1.0, r = w * std::fabs(std::sin(a));
        return TrackShowPlace{ X + side * 2.2 * r * std::sin(1.5 * a), Y - side * 3.9 * r * std::cos(1.5 * a), person, 1.0 };
    }
    case TrackShow::Line:
        return TrackShowPlace{ 5.45 + k * 0.78, 6.3 - 4.1 * w * std::cos(a), person, 1.0 };
    case TrackShow::March:
    {
        if (b >= TRACK_SHOW_LANDS)
        {
            // the drop: out into the ring
            const double u = trackShowSoft((b - TRACK_SHOW_LANDS) / 2.2), q = k / 7.0 * turn + turn / 2.0;
            return TrackShowPlace{ trackShowMix(5.45 + k * 0.78, X + 3.0 * std::cos(q), u), trackShowMix(2.2, Y + 4.0 * std::sin(q), u), person, 1.0 };
        }
        const double bar = trackFigBound(0.0, std::floor(b / 4.0), 7.0), u = trackShowSoft((b / 4.0 - std::floor(b / 4.0)) / 0.4);
        return TrackShowPlace{ 5.45 + k * 0.78, b < 4.0 ? 10.6 : 10.6 - 1.2 * (bar - 1.0 + u), person, 1.0 };
    }
    case TrackShow::Flower:
    {
        const double c = b / 8.0, u = (0.5 + 0.5 * w) * (c < 0.5 ? trackShowSoft(c / 0.5) : 1.0 - trackShowSoft((c - 0.5) / 0.46));
        double px = 0.0, py = 0.0;
        trackShowPetal(s, k, &px, &py);
        if (i >= 0 && i < TRACK_FIG_HEADS && s.seen.still[i])      // TRACK_APP_SHELF_R733
        {
            px = s.seen.petal[i][0];
            py = s.seen.petal[i][1];
        }
        return TrackShowPlace{ trackShowMix(TRACK_AIM_LINE * TRACK_AIM_WIDE + TRACK_AIM_COLUMN_X, px, u),
                               trackShowMix(TRACK_AIM_COLUMN_Y, py, u), trackShowMix(1.7, person, u), 1.0 };
    }
    case TrackShow::Climb:               // TRACK_APP_CLIMB_R731
    case TrackShow::Round:               // TRACK_APP_ROUND_R740
    case TrackShow::RoundSoft:
    {
        const double left = TRACK_SHOW_LANDS - b;
        const double high = trackShowRounds(s.id) ? trackRoundHigh(s.round, left) : TRACK_SHOW_LOW + (TRACK_SHOW_TOP - TRACK_SHOW_LOW) * trackShowClimbed(b);
        const double u = b < TRACK_SHOW_LANDS ? 0.0 : (0.5 + 0.5 * w) * trackShowSoft((b - TRACK_SHOW_LANDS) / TRACK_SHOW_OPENS);
        double px = 0.0, py = 0.0;
        trackShowPetal(s, k, &px, &py);
        if (i >= 0 && i < TRACK_FIG_HEADS && s.seen.still[i])      // TRACK_APP_SHELF_R733
        {
            px = s.seen.petal[i][0];
            py = s.seen.petal[i][1];
        }
        return TrackShowPlace{ trackShowMix(TRACK_AIM_LINE * TRACK_AIM_WIDE + TRACK_AIM_COLUMN_X, px, u), trackShowMix(TRACK_AIM_COLUMN_Y, py, u),
                               trackShowMix(high, person, u),
                               trackShowRounds(s.id) ? trackRoundLight(s.round, s.id == TrackShow::RoundSoft, i, left) : 1.0 };
    }
    case TrackShow::Orbit:               // TRACK_APP_BALL_R733
    {
        const double left = TRACK_SHOW_LANDS - b, light = trackOrbitLight(s.orbit, trackOrbitPlace(i), left);
        TrackShowPlace p{ 0.0, 0.0, person, 1.0 };
        trackOrbitFloor(s.orbit, i, left, &p.x, &p.y, &p.light);
        if (trackOrbitPlace(i) < 0)
            return p;
        const TrackShowPlace ball = trackShowBall(light);
        const double u = left > 0.0 ? 0.0 : trackShowSoft((-left - TRACK_ORBIT_HIT - 0.1) / (TRACK_ORBIT_OUT - TRACK_ORBIT_HIT - 0.4));
        return u <= 0.0 ? ball : TrackShowPlace{ trackShowMix(ball.x, p.x, u), trackShowMix(ball.y, p.y, u), trackShowMix(ball.z, p.z, u), light };
    }
    case TrackShow::Prop:
    {
        const double m = (k - 3) / 3.0, at = turn / 4.0 + 1.25 * w * std::sin(a);
        return TrackShowPlace{ X + 2.9 * m * std::cos(at), Y + 4.0 * m * std::sin(at), person, 1.0 };
    }
    case TrackShow::Hop:
    {
        static const double q[8][2] = { { 6.6, 2.7 }, { 7.0, 8.4 }, { 9.4, 6.6 }, { 6.2, 5.4 }, { 7.2, 10.4 }, { 6.9, 3.6 }, { 9.3, 7.6 }, { 6.4, 9.0 } };
        bool goes = false;
        const int m = trackShowHop(k < 4 ? 1 : 0, b, &goes);
        return TrackShowPlace{ q[m][0], q[m][1], person, goes ? 0.0 : 1.0 };
    }
    default:
        return TrackShowPlace{ X, Y, person, 1.0 };
    }
}

/** ... and where it is (TRACK_APP_PARTY_R731) */
inline TrackShowPlace trackShowAt(const TrackShow &s, int i, double b)
{
    if (s.id == TrackShow::Columns)      // TRACK_APP_LIFT_R739
        return trackColumnAt(i);
    TrackShowPlace p = trackShowMiddle(s, i, b);
    TrackPartyFrame f;
    if (s.spot != TrackParty::Middle && s.id != TrackShow::Flower && trackShowPillar(s.id) == false && trackShowParty(s.id, s.spot, &f))
        trackPartyMove(f, &p.x, &p.y);
    if (i >= 0 && i < TRACK_FIG_HEADS && s.seen.on[i])       // TRACK_APP_SHELF_R733
    {
        const std::vector<TrackShowSeen::Spot> &hop = s.seen.way[i][0];
        bool goes = false;
        const int m = s.id == TrackShow::Hop ? trackShowHop(s.who[i] < 4 ? 1 : 0, b, &goes) : -1;
        if (m >= 0 && size_t(m) < hop.size())
        {
            p.x = hop[size_t(m)].x;
            p.y = hop[size_t(m)].y;
        }
        else if (m < 0)
            trackShowSeenMove(s.seen, i, TRACK_SEEN_STEPS * (trackShowLands(s.id) ? b / s.seen.round : b / s.seen.round - std::floor(b / s.seen.round)),
                              s.way, &p.x, &p.y);
    }
    return p;
}

/** The bearing from a lamp to a place, and how far off straight down that is (over 90: the place hangs higher than the lamp), degrees */
inline void trackShowLook(const TrackAimHead &h, const TrackShowPlace &p, double *bearing, double *off)
{
    const double dx = p.x - (h.x + h.dx) * TRACK_AIM_WIDE, dy = p.y - (h.y + h.dy) * TRACK_AIM_LONG;
    *bearing = trackAimDeg(std::atan2(dy, dx));
    *off = trackAimDeg(std::atan2(std::hypot(dx, dy), h.high - p.z));
}

inline int trackShowPan16(double deg) { return int(trackFigBound(0.0, std::floor(deg / TRACK_AIM_PAN * 65536.0 + 0.5), 65535.0)); }
inline int trackShowTilt16(const TrackAimHead &h, double deg)
{
    return int(trackFigBound(0.0, std::floor((deg * 256.0 / trackAimRange(h) + 128.0) * 256.0 + 0.5), 65535.0));
}

/** A place as pan and tilt (16 bit), the way round that is nearest to where the head is (panNow, tiltNow) */
inline bool trackShowTo(int dmx, const TrackShowPlace &p, int *pan16, int *tilt16, int panNow, int tiltNow)
{
    if (std::fabs(p.z - TRACK_AIM_PERSON) < 0.005)           // the engine's own aim; it knows how to go by under a lamp too
        return trackAimAtRoom(dmx, p.x / TRACK_AIM_WIDE, p.y / TRACK_AIM_LONG, pan16, tilt16, panNow, tiltNow);
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    if (std::hypot(p.x - (h->x + h->dx) * TRACK_AIM_WIDE, p.y - (h->y + h->dy) * TRACK_AIM_LONG) < 0.02 && p.z < h->high)
    {
        *pan16 = panNow;                 // TRACK_APP_LIFT_R739: straight down, whichever way it is turned: only the tilt goes
        *tilt16 = trackShowTilt16(*h, h->lean + h->dLean);
        return true;
    }
    double b = 0.0, o = 0.0, best = 1e9;
    trackShowLook(*h, p, &b, &o);
    const double pNow = panNow / 65536.0 * TRACK_AIM_PAN, tNow = (tiltNow / 256.0 - 128.0) * trackAimRange(*h) / 256.0;
    for (int side = 1; side >= -1; side -= 2)
        for (int k = -2; k <= 3; k++)
        {
            const double pan = b - h->turn - h->dTurn + (side < 0 ? 180.0 : 0.0) + 360.0 * k, tilt = side * o + h->lean + h->dLean;
            if (pan < TRACK_AIM_STOP || pan > TRACK_AIM_PAN - TRACK_AIM_STOP || std::fabs(tilt) > trackAimRange(*h) / 2.0 - 1.0)
                continue;
            const double c = std::fabs(pan - pNow) + std::fabs(tilt - tNow);
            if (c < best)
            {
                best = c;
                *pan16 = trackShowPan16(pan);
                *tilt16 = trackShowTilt16(*h, tilt);
            }
        }
    return best < 1e9;
}

/** The way a head turns for a picture (for trackShowTo()'s panNow, tiltNow): of the ways that leave the whole of it room before the end
 *  stops, the one it is nearest to now. The picture is walked from beat `from` to beat `to` */
inline bool trackShowSide(const TrackShow &s, int i, int dmx, double from, double to, double panNow, double tiltNow, int *pan16, int *tilt16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    const int n = 256;
    double b = 0.0, o = 0.0, here = 0.0, off = 0.0, lo = 0.0, hi = 0.0, most = 0.0;
    for (int f = 0; f <= n; f++)
    {
        double q = 0.0;
        trackShowLook(*h, trackShowAt(s, i, from + (to - from) * f / n), &q, &o);
        b = f == 0 ? q : b + trackAimWrap(q - b);
        if (f == 0) { here = lo = hi = b; off = o; }
        lo = b < lo ? b : lo;
        hi = b > hi ? b : hi;
        most = o > most ? o : most;
    }
    const double range = trackAimRange(*h), pNow = panNow / 65536.0 * TRACK_AIM_PAN, tNow = (tiltNow / 256.0 - 128.0) * range / 256.0;
    double best = 1e18;
    for (int side = 1; side >= -1; side -= 2)
        for (int k = -4; k <= 5; k++)
        {
            const double shift = -h->turn - h->dTurn + (side < 0 ? 180.0 : 0.0) + 360.0 * k, pan = here + shift, tilt = side * off + h->lean + h->dLean;
            if (pan < TRACK_AIM_STOP || pan > TRACK_AIM_PAN - TRACK_AIM_STOP)
                continue;
            const double under = TRACK_AIM_PAN - TRACK_SHOW_END - (lo + shift), over = hi + shift - TRACK_SHOW_END;
            const double high = std::fabs(side * most + h->lean + h->dLean) - (range / 2.0 - 1.0);
            const double dp = std::fabs(pan - pNow), dt = std::fabs(tilt - tNow);
            const double cost = (dp > dt ? dp + 0.2 * dt : dt + 0.2 * dp)
                              + 1000.0 * ((under > 0.0 ? under : 0.0) + (over > 0.0 ? over : 0.0) + (high > 0.0 ? high : 0.0));
            if (cost < best)
            {
                best = cost;
                *pan16 = trackShowPan16(pan);
                *tilt16 = trackShowTilt16(*h, tilt);
            }
        }
    return best < 1e18;
}

/** How far beside its place a head's beam goes by now, metres */
inline double trackShowBeside(int dmx, const TrackShowPlace &p, double pan16, double tilt16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return 0.0;
    double b = 0.0, o = 0.0;
    trackAimLook(*h, pan16, tilt16, &b, &o);
    const double ux = std::cos(trackAimRad(b)) * std::sin(trackAimRad(o)), uy = std::sin(trackAimRad(b)) * std::sin(trackAimRad(o)), uz = -std::cos(trackAimRad(o));
    const double dx = p.x - (h->x + h->dx) * TRACK_AIM_WIDE, dy = p.y - (h->y + h->dy) * TRACK_AIM_LONG, dz = p.z - h->high;
    const double along = dx * ux + dy * uy + dz * uz;
    const double all = dx * dx + dy * dy + dz * dz;
    return along <= 0.0 ? std::sqrt(all) : std::sqrt(std::fmax(0.0, all - along * along));
}
/** ... and how much of its light it has there */
inline double trackShowKeeps(double beside) { return trackFigBound(0.0, (TRACK_SHOW_OUT - beside) / (TRACK_SHOW_OUT - TRACK_SHOW_KEEPS), 1.0); }

/** Who has which place: as few beams behind a pillar as can be, nobody straight under his own lamp or round and round. Once a picture */
inline void trackShowShare(TrackShow *s)
{
    const int H = TRACK_FIG_HEADS;
    for (int i = 0; i < H; i++)
        s->who[i] = i;
    if (s->id == TrackShow::Net || s->id == TrackShow::Columns)              // TRACK_APP_NET_R733: a way of its own for each
        return;
    if (s->id == TrackShow::None || s->id == TrackShow::One || s->id == TrackShow::Ball || s->id == TrackShow::Hop || s->id == TrackShow::Blink || s->id == TrackShow::Orbit)
        return;                      // (all on one place; his own lamps; the hop: the four to the left and the three over the bar side, who are
                                     // there in 0.4 s from any place of theirs to the next - 179 and 1 needed 1.3 with the other team)
    if (trackShowPillar(s->id))          // the flower's: it goes on as that
    {
        const int id = s->id;
        s->id = TrackShow::Flower;
        trackShowShare(s);
        s->id = id;
        return;
    }
    const double way = s->way, beats = s->id == TrackShow::March ? TRACK_SHOW_LANDS + 8.0 : (s->id == TrackShow::Flower ? 16.0 : trackShowRound(s->id));
    double cost[TRACK_FIG_HEADS][TRACK_FIG_HEADS];
    s->way = 1.0;
    for (int i = 0; i < H; i++)
    {
        const int dmx = trackFigRow(i);
        const TrackAimHead *h = trackAimHead(dmx);
        for (int k = 0; k < H; k++)
        {
            s->who[i] = k;
            double c = 0.0, was = 0.0, turn = 0.0, lo = 0.0, hi = 0.0;
            const int n = 64;
            for (int f = 0; f <= n; f++)
            {
                const TrackShowPlace p = trackShowAt(*s, i, beats * f / n * 0.999);
                const bool dark = p.light < 0.02 || (s->id == TrackShow::March && f * beats / n >= 31.0 && f * beats / n < 32.0);
                if (dark == false && trackAimSeesRoom(dmx, p.x / TRACK_AIM_WIDE, p.y / TRACK_AIM_LONG) == false)
                    c += 1.0 / n;
                if (s->id == TrackShow::Horizon && i == 0 && p.x < 1.0)
                    c += 1.0 / n;                            // (TRACK_APP_SHELF_R733: 132 along its own wall, behind the shelf: there is nobody there)
                const double dx = p.x - (h->x + h->dx) * TRACK_AIM_WIDE, dy = p.y - (h->y + h->dy) * TRACK_AIM_LONG, d = std::hypot(dx, dy);
                if (d < 1.3)                                 // (TRACK_APP_SHELF_R733: was 0.8 and 3.0; closer by the pan has to whip)
                    c += (1.3 - d) * 2.4 / n;
                const double b = trackAimDeg(std::atan2(dy, dx));
                if (f > 0)
                {
                    turn += trackAimWrap(b - was);
                    lo = turn < lo ? turn : lo;
                    hi = turn > hi ? turn : hi;
                }
                was = b;
            }
            if (s->id == TrackShow::Flower)
                c += (hi - lo) / TRACK_SHOW_WHIPS;           // (TRACK_APP_SHELF_R733: from the pillar and back in half a round: who has the least to turn)
            cost[i][k] = c + (hi - lo > 330.0 ? 2.0 : 0.0) + (std::fabs(turn) > 180.0 ? 2.0 : 0.0);
        }
    }
    int id[TRACK_FIG_HEADS] = { 0, 1, 2, 3, 4, 5, 6 };
    double best = 1e9;
    do
    {
        double c = 0.0;
        for (int i = 0; i < H; i++)
            c += cost[i][id[i]];
        if (c < best)
        {
            best = c;
            for (int i = 0; i < H; i++)
                s->who[i] = id[i];
        }
    } while (std::next_permutation(id, id + H));
    s->way = way;
}

/** TRACK_APP_SHELF_R733: who does not see his place, and where he goes instead. After trackShowShare(), once a picture. Where they meet or stand still - one,
 *  two, the snake, the hop - at every moment; in a picture on the move only a head that is without its place more than two fifths of the time */
inline void trackShowSees(TrackShow *s)
{
    const double way = s->way;
    s->seen = TrackShowSeen();
    if (s->id == TrackShow::Columns)     // TRACK_APP_LIFT_R739: they are where they are seen
        return;
    TrackShowSeen seen;
    const bool strict = s->id == TrackShow::One || s->id == TrackShow::Two || s->id == TrackShow::Snake;
    const bool moves = strict || s->id == TrackShow::Ring || s->id == TrackShow::Line || s->id == TrackShow::March || s->id == TrackShow::Prop || s->id == TrackShow::Ball;
    seen.round = trackShowLands(s->id) ? TRACK_SHOW_LANDS + 8.0 : trackShowRound(s->id);
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const int dmx = trackFigRow(i);
        if (s->id == TrackShow::Flower || trackShowPillar(s->id))
        {
            double x = 0.0, y = 0.0;
            trackShowPetal(*s, s->who[i], &x, &y);
            seen.still[i] = trackSeenNearest(dmx, &x, &y) == false;
            seen.petal[i][0] = x;
            seen.petal[i][1] = y;
        }
        else if (s->id == TrackShow::Hop)
        {
            const int team = s->who[i] < 4 ? 1 : 0;
            seen.way[i][0].assign(8, TrackShowSeen::Spot{ 0.0f, 0.0f, 0.0f });
            for (int k = 0; k < 4; k++)                      // its team's places, each in the moment it stands there
            {
                const double b = 4.0 * k + (team == 1 ? 1.0 : 3.0);
                bool goes = false;
                TrackShowPlace p = trackShowAt(*s, i, b);
                seen.on[i] = (trackSeenNearest(dmx, &p.x, &p.y) == false) || seen.on[i];
                seen.way[i][0][size_t(trackShowHop(team, b, &goes))] = TrackShowSeen::Spot{ float(p.x), float(p.y), 0.0f };
            }
        }
        else if (moves && std::fabs(trackShowAt(*s, i, 0.0).z - TRACK_AIM_PERSON) < 0.005)
            for (int k = 0; k < TRACK_SEEN_WAYS; k++)
            {
                int hidden = 0;
                s->way = 0.55 + 0.225 * k;
                const auto at = [&](int f, double *x, double *y) {
                    const TrackShowPlace p = trackShowAt(*s, i, seen.round * f / TRACK_SEEN_STEPS);
                    *x = p.x;
                    *y = p.y;
                };
                for (int f = 0; f < TRACK_SEEN_STEPS; f++)
                {
                    double x = 0.0, y = 0.0;
                    at(f, &x, &y);
                    hidden += trackSeen(dmx, x, y) && trackSeenUnder(x, y) == false ? 0 : 1;
                }
                if (hidden > (strict ? 0 : 2 * TRACK_SEEN_STEPS / 5))
                {
                    trackShowSeenWay(dmx, trackShowLands(s->id) == false, at, &seen.way[i][k]);
                    seen.on[i] = true;
                }
            }
    }
    s->way = way;
    s->seen = seen;
}

/** What the motors are asked for, of what they can (1 = just; TRACK_FIG_PAN, _TILT), when a beat of the picture takes `seconds`. The
 *  hop: its longest move, which has one beat in the dark. The fastest thirtieth is let off: by under a lamp the pan stays behind for a moment */
inline double trackShowAsks(const TrackShow &s, double seconds)
{
    double worst = 0.0;
    const double beats = trackShowLands(s.id) ? TRACK_SHOW_LANDS : trackShowRound(s.id);
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const int dmx = trackFigRow(i);
        int pan = 32768, tilt = 32768;
        if (trackShowSide(s, i, dmx, 0.0, beats, 32768.0, 32768.0, &pan, &tilt) == false)
            continue;
        if (s.id == TrackShow::Hop)
        {
            for (int k = 0; k <= 8; k++)
            {
                const int p0 = pan, t0 = tilt;
                trackShowTo(dmx, trackShowAt(s, i, 0.5 + 2.0 * k), &pan, &tilt, p0, t0);
                if (k > 0)
                    worst = std::fmax(worst, std::fmax(std::fabs(double(pan - p0)) / 256.0 / TRACK_FIG_PAN, std::fabs(double(tilt - t0)) / 256.0 / TRACK_FIG_TILT) / seconds);
            }
            continue;
        }
        const int n = 240;
        double v[240];
        trackShowTo(dmx, trackShowAt(s, i, 0.0), &pan, &tilt, pan, tilt);
        for (int f = 1; f <= n; f++)
        {
            const int p0 = pan, t0 = tilt;
            trackShowTo(dmx, trackShowAt(s, i, beats * f / n * 0.9999), &pan, &tilt, p0, t0);
            const double dt = beats / n * seconds;
            v[f - 1] = std::fmax(std::fabs(double(pan - p0)) / 256.0 / dt / TRACK_FIG_PAN, std::fabs(double(tilt - t0)) / 256.0 / dt / TRACK_FIG_TILT);
        }
        std::sort(v, v + n);
        worst = std::fmax(worst, v[n - 1 - n / 30]);
    }
    return worst;
}

#endif // TRACKSHOWS_H
