/*
  Q Light Controller Plus - TRACK
  trackaim.h

  Where a moving head's light lands in the room, and how to send it to a place (TRACK_APP_AIM_R710).

  Tobias 12-25: "ift. touch funktionen i busking, ved du nok ikke helt hvordan moving heads vender saa du kan sigte
  dem det samme sted ... Du kan maaske bruge CENTER COLUMN ... til at maale/regne ud, hvordan de forskellige moving
  heads vender". Nobody has to teach the heads: his own show does. "Soejle stop" sends all seven to the pillar under
  the wine shelf, his DISCO scenes send six of them to the ball, START and START FADE reach the same place from both
  sides of a head. From those aims every lamp's turn on its clamp, its lean and its place (the drawing is a sketch:
  at most 21 px of 560 x 896 away from it), the tilt's real range and the ball's place come out together.

    bearing (x to the right, y to the back wall, degrees) = pan x 540 / 256 + turn
    off straight down                                     = (tilt - 128) x 201 / 256 - lean ; a minus: the bearing turned half round
    lands beside the lamp by                              TRACK_AIM_DEEP x tan(off)

  TILT IS 201 DEGREES (+- 5), not the 270 of the fixture's paper: with 270 the ball and the column would have to be
  both above and below the lamps at once. So 48 units of tilt are 38 degrees, not 50.

  The plane is a person's height (about 1.5 m, 1.3 m under the lamps), not the floor. How deep it is, is the one thing
  the show does not say; it only moves WHERE THE BEAMS CROSS up or down (0.3 m or so), they cross over the finger anyway.

  Room places are the map's: x 0 left .. 1 right, y 0 the DJ .. 1 the back wall. Pan and tilt are 0..65535 (coarse x 256
  + fine). Plain C++, one thread (the GUI's). How it was worked out, and how wrong it can be: AIM.md of round 17.
*/

#ifndef TRACKAIM_H
#define TRACKAIM_H

#include <cmath>

#define TRACK_AIM_PAN      540.0     // degrees over the whole pan (his aims say 545 +- 10)
#define TRACK_AIM_TILT     201.0     // degrees over the whole tilt (his aims; the paper says 270)
#define TRACK_AIM_ASPECT   1.6       // the room's depth over its width (his drawing, 560 x 896)
#define TRACK_AIM_DEEP     0.118     // a person's height under the lamps, in room widths
#define TRACK_AIM_STOP     5.0       // degrees kept clear of an end stop
#define TRACK_AIM_LAZY     0.018     // under the lamp itself the pan may stay behind by this much (room widths)

/** One head: its place (0..1, 0..1), its turn on the clamp and its lean (degrees), and what his corrections add (dRange:
 *  how much more its tilt turns than TRACK_AIM_TILT, a share) */
struct TrackAimHead
{
    int dmx;
    double x, y, turn, lean;
    double dx, dy, dTurn, dLean, dRange;
};

/** What he showed in SETUP > ROOM > AIM: with this pan and tilt the light is HERE on the map */
struct TrackAimPoint
{
    int pan16, tilt16;
    double x, y;
};

struct TrackAimRoom
{
    TrackAimHead heads[7];
    double ballX, ballY;             // where his DISCO scenes cross (the drawing has the ball at 0.504, 0.060)
    double pillars[4][4];            // x0, x1, y0, y1 as TrackEngine::roomShape(): from floor to ceiling, they stop a beam
};

inline TrackAimRoom &trackAimRoom()
{
    // TRACK_AIM_TABLE (aim/table.py from his show, PSMAIN.qxw d43c5b0c)
    static TrackAimRoom room = {
        { { 132, 0.0227, 0.1405,  -5.9, -0.6, 0, 0, 0, 0, 0 },
          {  96, 0.1214, 0.3597,  16.6, -2.1, 0, 0, 0, 0, 0 },
          {  41, 0.4366, 0.5619, -87.1, -4.1, 0, 0, 0, 0, 0 },
          {  23, 0.4471, 0.2351, -69.4,  0.9, 0, 0, 0, 0, 0 },
          {  59, 0.7265, 0.1578, -83.0, -0.4, 0, 0, 0, 0, 0 },
          { 179, 0.7338, 0.4011, -73.7, -1.8, 0, 0, 0, 0, 0 },
          {   1, 0.7330, 0.6822, -79.1,  0.2, 0, 0, 0, 0, 0 } },
        0.563, 0.126,
        { { 0.296, 0.404, 0.280, 0.353 }, { 0.291, 0.513, 0.799, 0.875 },
          { 0.757, 0.878, 0.280, 0.364 }, { 0.696, 0.887, 0.793, 0.872 } } };
    return room;
}

inline TrackAimHead *trackAimHead(int dmx)
{
    TrackAimRoom &room = trackAimRoom();
    for (int i = 0; i < 7; i++)
    {
        if (room.heads[i].dmx == dmx)
            return &room.heads[i];
    }
    return nullptr;
}

inline bool trackAimKnows(int dmx) { return trackAimHead(dmx) != nullptr; }

inline double trackAimRad(double deg) { return deg * 0.017453292519943295; }
inline double trackAimDeg(double rad) { return rad * 57.29577951308232; }
/** an angle brought to -180 .. 180 */
inline double trackAimWrap(double deg) { return deg - 360.0 * std::floor((deg + 180.0) / 360.0); }

/** The degrees over the whole tilt of one head */
inline double trackAimRange(const TrackAimHead &h) { return TRACK_AIM_TILT * (1.0 + h.dRange); }

/** Where a head's beam goes: its bearing and how far it is off straight down (0 = the floor under it, 90 = level) */
inline void trackAimLook(const TrackAimHead &h, double pan16, double tilt16, double *bearing, double *off)
{
    const double lean = h.lean + h.dLean, turn = h.turn + h.dTurn;
    const double o = (tilt16 / 256.0 - 128.0) * trackAimRange(h) / 256.0 - lean;
    const double b = pan16 / 65536.0 * TRACK_AIM_PAN + turn;
    *bearing = trackAimWrap(o < 0.0 ? b + 180.0 : b);
    *off = std::fabs(o);
}

/** The way from (x0, y0) along (ux, uy) until a box's side: < 0 when it misses it (or starts inside) */
inline double trackAimHitsBox(const double box[4], double x0, double y0, double ux, double uy)
{
    if (x0 >= box[0] && x0 <= box[1] && y0 >= box[2] && y0 <= box[3])
        return -1.0;
    double in = 0.0, out = 1e9;
    const double p[2] = { x0, y0 }, u[2] = { ux, uy };
    for (int a = 0; a < 2; a++)
    {
        const double lo = box[2 * a], hi = box[2 * a + 1];
        if (std::fabs(u[a]) < 1e-12)
        {
            if (p[a] < lo || p[a] > hi)
                return -1.0;
            continue;
        }
        double t0 = (lo - p[a]) / u[a], t1 = (hi - p[a]) / u[a];
        if (t0 > t1) { const double t = t0; t0 = t1; t1 = t; }
        if (t0 > in) in = t0;
        if (t1 < out) out = t1;
    }
    return in <= out && in > 0.0 ? in : -1.0;
}

/** Where the light of head `dmx` lands with this pan and tilt: at a person's height, or where a wall or a pillar
 *  stops it before that (*wall true; a level or rising beam always ends there). False: a head this room has not. */
inline bool trackAimLands(int dmx, int pan16, int tilt16, double *x, double *y, bool *wall)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    double b = 0.0, o = 0.0;
    trackAimLook(*h, pan16, tilt16, &b, &o);
    const double hx = h->x + h->dx, hy = h->y + h->dy;
    const double ux = std::cos(trackAimRad(b)), uy = std::sin(trackAimRad(b)) / TRACK_AIM_ASPECT;   // one width along, in map units
    double way = o < 89.0 ? TRACK_AIM_DEEP * std::tan(trackAimRad(o)) : 1e6;
    bool stopped = false;
    double edge = 1e6;                                       // the walls
    if (ux > 1e-9 && (1.0 - hx) / ux < edge) edge = (1.0 - hx) / ux;
    if (ux < -1e-9 && (0.0 - hx) / ux < edge) edge = (0.0 - hx) / ux;
    if (uy > 1e-9 && (1.0 - hy) / uy < edge) edge = (1.0 - hy) / uy;
    if (uy < -1e-9 && (0.0 - hy) / uy < edge) edge = (0.0 - hy) / uy;
    for (int i = 0; i < 4; i++)                              // the pillars
    {
        const double hit = trackAimHitsBox(trackAimRoom().pillars[i], hx, hy, ux, uy);
        if (hit >= 0.0 && hit < edge)
            edge = hit;
    }
    if (edge < 0.0) edge = 0.0;
    if (way > edge) { way = edge; stopped = true; }
    if (x != nullptr) *x = hx + ux * way;
    if (y != nullptr) *y = hy + uy * way;
    if (wall != nullptr) *wall = stopped;
    return true;
}

/** Can this head's light reach the place, or does a pillar stand between? (a place ON a pillar is reached) */
inline bool trackAimSees(int dmx, double x, double y)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    const double hx = h->x + h->dx, hy = h->y + h->dy;
    for (int i = 0; i < 4; i++)
    {
        const double *box = trackAimRoom().pillars[i];
        if (x >= box[0] && x <= box[1] && y >= box[2] && y <= box[3])
            continue;
        const double hit = trackAimHitsBox(box, hx, hy, x - hx, y - hy);
        if (hit >= 0.0 && hit < 1.0)
            return false;
    }
    return true;
}

/** How far (room widths) a head hangs from a place: the nearest two or three go to the finger. < 0: not a head we know */
inline double trackAimAway(int dmx, double x, double y)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return -1.0;
    return std::hypot(x - h->x - h->dx, (y - h->y - h->dy) * TRACK_AIM_ASPECT);
}

/** Pan and tilt that send head `dmx` to a place, the shortest way from where it is (panNow16 / tiltNow16, under 0 =
 *  not known). Every place has two or three answers (the pan goes round one and a half times, and the tilt over the top
 *  is the other side): the one that is reached first is taken, a little dearer close to an end stop, never past it. A
 *  finger that moves a little keeps the answer it had: any other is half a turn away. Straight under the lamp the
 *  bearing means nothing, so there the pan stays and the tilt does the work. False: a head this room has not. */
inline bool trackAimAt(int dmx, double x, double y, int *pan16, int *tilt16, int panNow16, int tiltNow16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr || std::isfinite(x) == false || std::isfinite(y) == false)
        return false;
    x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x);
    y = y < 0.0 ? 0.0 : (y > 1.0 ? 1.0 : y);
    const double turn = h->turn + h->dTurn, lean = h->lean + h->dLean;
    const double ax = x - h->x - h->dx, ay = (y - h->y - h->dy) * TRACK_AIM_ASPECT;
    const double way = std::hypot(ax, ay);
    const double want = way > 1e-9 ? trackAimDeg(std::atan2(ay, ax)) - turn : 0.0;     // the pan, this side
    const double panNow = panNow16 < 0 ? TRACK_AIM_PAN / 2.0 : panNow16 / 65536.0 * TRACK_AIM_PAN;
    const double range = trackAimRange(*h);
    const double tiltNow = tiltNow16 < 0 ? 0.0 : (tiltNow16 / 256.0 - 128.0) * range / 256.0;
    // under the lamp the pan may stay behind: whole TRACK_AIM_LAZY at the lamp, nothing from three times that out
    double lazy = TRACK_AIM_LAZY * (3.0 * TRACK_AIM_LAZY - way) / (2.0 * TRACK_AIM_LAZY);
    lazy = lazy < 0.0 ? 0.0 : (lazy > TRACK_AIM_LAZY ? TRACK_AIM_LAZY : lazy);
    const double behind = way <= lazy ? 90.0 : trackAimDeg(std::asin(lazy / way));
    const double tiltEnd = range / 2.0 - 1.0;
    double best = 1e9, bestPan = 0.0, bestTilt = 0.0;
    for (int side = 1; side >= -1; side -= 2)
    {
        for (int k = -2; k <= 3; k++)
        {
            const double whole = want + (side < 0 ? 180.0 : 0.0) + 360.0 * k;           // the pan that looks right at it
            double pan = whole;
            if (panNow >= whole - behind && panNow <= whole + behind) pan = panNow;
            else if (panNow < whole) pan = whole - behind;
            else pan = whole + behind;
            if (pan < TRACK_AIM_STOP) pan = TRACK_AIM_STOP;
            if (pan > TRACK_AIM_PAN - TRACK_AIM_STOP) pan = TRACK_AIM_PAN - TRACK_AIM_STOP;
            if (std::fabs(pan - whole) > behind + 1e-6)
                continue;                                                                  // past an end stop
            const double tilt = side * trackAimDeg(std::atan(way * std::cos(trackAimRad(pan - whole)) / TRACK_AIM_DEEP)) + lean;
            if (std::fabs(tilt) > tiltEnd)
                continue;
            const double dPan = std::fabs(pan - panNow), dTilt = std::fabs(tilt - tiltNow);
            const double end = pan < TRACK_AIM_PAN / 2.0 ? pan : TRACK_AIM_PAN - pan;
            double cost = dPan > dTilt ? dPan + 0.1 * dTilt : dTilt + 0.1 * dPan;       // both motors run at once
            if (end < 45.0)
                cost += 0.5 * (45.0 - end);                                                // room left for the stroke
            if (cost < best) { best = cost; bestPan = pan; bestTilt = tilt; }
        }
    }
    if (best >= 1e9)
        return false;
    const long p = std::lround(bestPan / TRACK_AIM_PAN * 65536.0);
    const long t = std::lround((bestTilt * 256.0 / range + 128.0) * 256.0);
    if (pan16 != nullptr) *pan16 = int(p < 0 ? 0 : (p > 65535 ? 65535 : p));
    if (tilt16 != nullptr) *tilt16 = int(t < 0 ? 0 : (t > 65535 ? 65535 : t));
    return true;
}

/** Degrees between a head's beam and the disco ball, seen from the head. < 0: a head this room has not */
inline double trackAimOffBall(int dmx, int pan16, int tilt16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return -1.0;
    double b = 0.0, o = 0.0;
    trackAimLook(*h, pan16, tilt16, &b, &o);
    const TrackAimRoom &room = trackAimRoom();
    const double to = std::atan2((room.ballY - h->y - h->dy) * TRACK_AIM_ASPECT, room.ballX - h->x - h->dx);
    // the ball hangs level with the lamps (3 +- 7 px of 896 above them)
    double c = std::sin(trackAimRad(o)) * std::cos(trackAimRad(b) - to);
    c = c > 1.0 ? 1.0 : (c < -1.0 ? -1.0 : c);
    return trackAimDeg(std::acos(c));
}

/** SETUP > ROOM > AIM: what he showed for one head, all its points at once (one or two; more are fine). `count` 0 =
 *  RESET, the worked-out aim again. After it trackAimLands() and trackAimAt() go through his points: they turn and lean
 *  the head, and move it a little on the map, each as far as the worked-out aim is unsure of it. A point on a wall or a
 *  pillar tells only the bearing. The best points are half a room width from the lamp or less, and well apart: one
 *  takes the usual miss from 4.7 to 3.4 % of the room's width, two take it to 1.1 %.
 *  False (and nothing changed): an unknown head, or points that no turn and lean can bring together. */
inline bool trackAimSetPoints(int dmx, const TrackAimPoint *points, int count)
{
    TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr || (count > 0 && points == nullptr))
        return false;
    if (count <= 0)
    {
        h->dx = h->dy = h->dTurn = h->dLean = h->dRange = 0.0;
        return true;
    }
    if (count > 8)
        count = 8;
    // place x, place y, turn, lean, tilt range: how unsure the worked-out aim is of each (AIM.md)
    const double prior[5] = { 0.025, 0.015, 5.0, 2.2, 0.026 };
    const double cap[5] = { 0.02, 0.012, 10.0, 5.0, 0.02 };
    double v[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
    TrackAimHead t = *h;
    // the errors of a try, in degrees: beside the point, and short of it or past it
    auto errors = [&](const double q[5], double *e) {
        t.dx = q[0]; t.dy = q[1]; t.dTurn = q[2]; t.dLean = q[3]; t.dRange = q[4];
        for (int i = 0; i < count; i++)
        {
            double b = 0.0, o = 0.0;
            trackAimLook(t, points[i].pan16, points[i].tilt16, &b, &o);
            const double ax = points[i].x - t.x - t.dx, ay = (points[i].y - t.y - t.dy) * TRACK_AIM_ASPECT;
            const double way = std::hypot(ax, ay), off = trackAimDeg(std::atan(way / TRACK_AIM_DEEP));
            bool stop = points[i].x < 0.005 || points[i].x > 0.995 || points[i].y < 0.003 || points[i].y > 0.997;
            for (int k = 0; k < 4 && stop == false; k++)      // on a pillar, or right at the side of it he sees lit
            {
                const double *box = trackAimRoom().pillars[k];
                const double hit = way > 1e-6 ? trackAimHitsBox(box, t.x + t.dx, t.y + t.dy, ax / way, ay / way / TRACK_AIM_ASPECT) : -1.0;
                stop = (points[i].x >= box[0] && points[i].x <= box[1] && points[i].y >= box[2] && points[i].y <= box[3])
                       || (hit >= 0.0 && std::fabs(hit - way) < 0.003);
            }
            const double w = std::sin(trackAimRad(off));      // under the lamp a bearing says nothing
            e[2 * i] = way > 1e-6 ? trackAimWrap(b - trackAimDeg(std::atan2(ay, ax))) * w : 0.0;
            e[2 * i + 1] = stop && o > off ? 0.0 : o - off;   // stopped on its way: it is only known to go at least that far
        }
    };
    // a head that was hung anew looks altogether elsewhere: then the turn starts there, and is as unsure as before
    double hung = 0.0;
    {
        double most = 0.02;
        for (int i = 0; i < count; i++)
        {
            const double ax = points[i].x - h->x, ay = (points[i].y - h->y) * TRACK_AIM_ASPECT, way = std::hypot(ax, ay);
            if (way <= most)
                continue;
            most = way;
            t.dx = t.dy = t.dTurn = t.dLean = t.dRange = 0.0;
            double b = 0.0, o = 0.0;
            trackAimLook(t, points[i].pan16, points[i].tilt16, &b, &o);
            hung = trackAimWrap(trackAimDeg(std::atan2(ay, ax)) - b);
        }
        if (std::fabs(hung) < 25.0)
            hung = 0.0;
        v[2] = hung;
    }
    double e[16] = { 0.0 }, g[16] = { 0.0 };
    for (int round = 0; round < 40; round++)
    {
        errors(v, e);
        double a[5][6] = { { 0 } };
        double slope[5][16] = { { 0.0 } };
        for (int j = 0; j < 5; j++)
        {
            const double step = prior[j] * 1e-3;
            double q[5] = { v[0], v[1], v[2], v[3], v[4] };
            q[j] += step;
            errors(q, g);
            for (int i = 0; i < 2 * count; i++)
                slope[j][i] = (g[i] - e[i]) / step;
        }
        const double sharp = 1.0 / (0.3 * 0.3);              // he sets the cross to a third of a degree
        for (int j = 0; j < 5; j++)
        {
            for (int k = 0; k < 5; k++)
                for (int i = 0; i < 2 * count; i++)
                    a[j][k] += slope[j][i] * slope[k][i] * sharp;
            for (int i = 0; i < 2 * count; i++)
                a[j][5] -= slope[j][i] * e[i] * sharp;
            a[j][j] += 1.0 / (prior[j] * prior[j]);
            a[j][5] -= (v[j] - (j == 2 ? hung : 0.0)) / (prior[j] * prior[j]);
        }
        for (int j = 0; j < 5; j++)                          // (positive by the priors: no pivoting needed)
            for (int k = j + 1; k < 5; k++)
            {
                const double f = a[k][j] / a[j][j];
                for (int i = j; i < 6; i++) a[k][i] -= f * a[j][i];
            }
        double most = 0.0, s[5] = { 0, 0, 0, 0, 0 };
        for (int j = 4; j >= 0; j--)
        {
            s[j] = a[j][5];
            for (int k = j + 1; k < 5; k++) s[j] -= a[j][k] * s[k];
            s[j] /= a[j][j];
            if (std::isfinite(s[j]) == false)
                return false;
            if (std::fabs(s[j]) / cap[j] > most) most = std::fabs(s[j]) / cap[j];
        }
        for (int j = 0; j < 5; j++)
            v[j] += most > 1.0 ? s[j] / most : s[j];          // the whole step shorter, never bent
        if (most < 1e-5)
            break;
    }
    errors(v, e);
    for (int i = 0; i < 2 * count; i++)
        if (std::fabs(e[i]) > 5.0)
            return false;
    if (std::fabs(v[0]) > 0.15 || std::fabs(v[1]) > 0.10 || std::fabs(v[3]) > 25.0 || std::fabs(v[4]) > 0.25)
        return false;
    h->dx = v[0]; h->dy = v[1]; h->dTurn = trackAimWrap(v[2]); h->dLean = v[3]; h->dRange = v[4];
    return true;
}

/** Every head as worked out again */
inline void trackAimResetAll()
{
    for (int i = 0; i < 7; i++)
        trackAimSetPoints(trackAimRoom().heads[i].dmx, nullptr, 0);
}

#endif // TRACKAIM_H
