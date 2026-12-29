/*
  Q Light Controller Plus - TRACK
  trackaim.h

  Where a moving head's light lands in the room, and how to send it to a place (TRACK_APP_AIM_R710).

  Tobias 12-25: "ift. touch funktionen i busking, ved du nok ikke helt hvordan moving heads vender saa du kan sigte
  dem det samme sted ... Du kan maaske bruge CENTER COLUMN ... til at maale/regne ud, hvordan de forskellige moving
  heads vender". Nobody has to teach the heads: his own show does. "Soejle stop" sends all seven to the pillar under
  the wine shelf, his DISCO scenes send six of them to the ball, START and START FADE reach the same place from both
  sides of a head. From those aims every lamp's turn on its clamp and its lean, the tilt's real range and the ball's place
  come out together.

  TRACK_APP_TRUEROOM_R720 (Tobias 12-26: "Aim er dog lidt skaevt paa movingheads"). Until now the lamps' places were a
  sketch's, the room had the sketch's shape and all seven hung equally high. He has measured: from lamp to lamp, to the walls,
  and every lamp's height. Those measures and his own scenes' aims fit together (r35: fit3.py): all his aims are met within 1.6
  degrees, his places within 14 cm, his heights within 16 cm. So everything about aim is reckoned in the REAL room:

    the MAP is the page's language and stays his drawing: x 0 left .. 1 right, y 0 the DJ .. 1 the back wall, 560 x 896
    the ROOM lies under it: the same 0 .. 1, but TRACK_AIM_WIDE x TRACK_AIM_LONG metres. Lengths are room widths both ways (a
    metre = 1 / TRACK_AIM_WIDE), y here = the room's y x TRACK_AIM_ASPECT
    trackAimIn() goes from map to room and trackAimOut() back. They are the same but round the pillar under the wine shelf: his
    scenes meet 0.6 m beside where it is drawn, so a finger on the drawn pillar means the real one

    bearing (x to the right, y to the back wall, degrees) = pan x 540 / 256 + turn
    off straight down                                     = (tilt - 128) x 196 / 256 - lean ; a minus: the bearing turned half round
    lands beside the lamp by                              (the lamp's height - a person's) x tan(off)

  TILT IS 196 DEGREES (+- 4), not the 270 of the fixture's paper: with 270 the ball and the column would have to be
  both above and below the lamps at once. So 48 units of tilt are 37 degrees, not 50.

  The plane is a person's height (1.5 m), not the floor: 1.4 m under the lowest lamp, 2.4 m under the highest.

  Pan and tilt are 0..65535 (coarse x 256 + fine). Plain C++, one thread (the GUI's). How it was worked out the first time:
  AIM.md of round 17.
*/

#ifndef TRACKAIM_H
#define TRACKAIM_H

#include <cmath>

#define TRACK_AIM_PAN      540.0     // degrees over the whole pan (his aims say 545 +- 10)
#define TRACK_AIM_TILT     196.2     // degrees over the whole tilt (his aims; the paper says 270)
/* The room, metres. These two are worked out from where the lamps stand on the drawing and how far apart they really hang; Tobias
 * may give the true ones: put them here, everything follows them */
#define TRACK_AIM_WIDE     11.2      // from the left wall to the right one
#define TRACK_AIM_LONG     14.0      // from the DJ's wall to the back wall
#define TRACK_AIM_LINE     0.729     // where on the map the line of 59, 179 and 1 is: the table's x 0
#define TRACK_AIM_PERSON   1.5       // the plane: a person's height
#define TRACK_AIM_ASPECT   (TRACK_AIM_LONG / TRACK_AIM_WIDE)         // the real room's depth over its width (the DRAWING's is 1.6: 560 x 896)
#define TRACK_AIM_METRE    (1.0 / TRACK_AIM_WIDE)                    // a metre in room widths
#define TRACK_AIM_STOP     5.0       // degrees kept clear of an end stop
#define TRACK_AIM_LAZY     (0.189 * TRACK_AIM_METRE)                 // under the lamp itself the pan may stay behind by this much
/* the pillar just under the wine shelf: where it is drawn (the map; "korrekt"), where his "Soejle stop" makes the seven beams meet
 * (metres, as the table), and how far round it the map gives way: less than to lamp 23 */
#define TRACK_AIM_PILLAR_X 0.350
#define TRACK_AIM_PILLAR_Y 0.3165
#define TRACK_AIM_COLUMN_X -3.67
#define TRACK_AIM_COLUMN_Y 4.70
#define TRACK_AIM_ROUND    1.28

/** One head: its place in the room (0..1, 0..1), its turn on the clamp and its lean (degrees), how high it hangs (metres), and what
 *  his corrections add (dRange: how much more its tilt turns than TRACK_AIM_TILT, a share) */
struct TrackAimHead
{
    int dmx;
    double x, y, turn, lean, high;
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
    double ballX, ballY, ballHigh;   // where his DISCO scenes cross (the drawing has the ball at 0.504, 0.060), and how high, metres
    double pillars[4][4];            // x0, x1, y0, y1 in the room: from floor to ceiling, they stop a beam. As TrackEngine::roomShape()
                                     // has them on the map, but the first one stands where his scenes meet
    double wide, aspect, person, tilt;                       // metres across, depth over width, a person's height, the tilt's degrees
    double first, last;              // from the DJ, room widths: head 132 and head 1, the first and the last of the row
    bool sketch;                     // trackAimSketch()
};

inline TrackAimRoom trackAimBuild()
{
    // TRACK_AIM_TABLE (r35/build/fit/table.py: his measures of 12-26 and his show, PSMAIN.qxw d43c5b0c). Metres: from the line of 59, 179
    // and 1 (minus = left), from the DJ's wall, over the floor; then turn and lean
    static const double table[7][6] = {
        { 132, -7.85, 0.45, 2.86,   3.7, -5.1 },
        {  96, -6.50, 6.31, 3.06,   8.1, -0.5 },
        {  41, -3.00, 7.93, 3.92, -89.6,  3.7 },
        {  23, -3.17, 3.68, 2.94, -78.3,  1.0 },
        {  59, -0.03, 1.85, 3.21, -87.6,  0.6 },
        { 179,  0.06, 5.67, 3.25, -80.9, -2.2 },
        {   1, -0.01, 9.22, 3.24, -85.1, -0.3 } };
    TrackAimRoom room = { {}, TRACK_AIM_LINE - 2.15 / TRACK_AIM_WIDE, 1.40 / TRACK_AIM_LONG, 3.03,
        { { 0.296, 0.404, 0.280, 0.353 }, { 0.291, 0.513, 0.799, 0.875 },
          { 0.757, 0.878, 0.280, 0.382 }, { 0.696, 0.887, 0.793, 0.872 } },      // TRACK_APP_SHELF_R733: the third 0.25 m deeper: his START meets it
        TRACK_AIM_WIDE, TRACK_AIM_ASPECT, TRACK_AIM_PERSON, TRACK_AIM_TILT,
        table[0][2] / TRACK_AIM_WIDE, table[6][2] / TRACK_AIM_WIDE, false };
    for (int i = 0; i < 7; i++)
    {
        TrackAimHead &h = room.heads[i];
        h.dmx = int(table[i][0]);
        h.x = TRACK_AIM_LINE + table[i][1] / TRACK_AIM_WIDE;
        h.y = table[i][2] / TRACK_AIM_LONG;
        h.high = table[i][3];
        h.turn = table[i][4];
        h.lean = table[i][5];
        h.dx = h.dy = h.dTurn = h.dLean = h.dRange = 0.0;
    }
    const double x = TRACK_AIM_LINE + TRACK_AIM_COLUMN_X / TRACK_AIM_WIDE, y = TRACK_AIM_COLUMN_Y / TRACK_AIM_LONG;
    room.pillars[0][0] += x - TRACK_AIM_PILLAR_X;
    room.pillars[0][1] += x - TRACK_AIM_PILLAR_X;
    room.pillars[0][2] += y - TRACK_AIM_PILLAR_Y;
    room.pillars[0][3] += y - TRACK_AIM_PILLAR_Y;
    return room;
}

inline TrackAimRoom &trackAimRoom()
{
    static TrackAimRoom room = trackAimBuild();
    return room;
}

/** The room as it was reckoned until R720. Only for HOW MANY BEATS a figure's round and a programme's step take (TrackHeads::round(),
 *  trackFigStep()): the engine changes looks, colours and lamps when a figure is done, so those lengths decide who lights when, and
 *  that is not what he asked about. Where the light goes, how big a figure is and what the motors can follow is reckoned in the
 *  real room */
inline const TrackAimRoom &trackAimSketch()
{
    static const TrackAimRoom room = {
        { { 132, 0.0227, 0.1405,  -5.9, -0.6, 2.66385, 0, 0, 0, 0, 0 },
          {  96, 0.1214, 0.3597,  16.6, -2.1, 2.66385, 0, 0, 0, 0, 0 },
          {  41, 0.4366, 0.5619, -87.1, -4.1, 2.66385, 0, 0, 0, 0, 0 },
          {  23, 0.4471, 0.2351, -69.4,  0.9, 2.66385, 0, 0, 0, 0, 0 },
          {  59, 0.7265, 0.1578, -83.0, -0.4, 2.66385, 0, 0, 0, 0, 0 },
          { 179, 0.7338, 0.4011, -73.7, -1.8, 2.66385, 0, 0, 0, 0, 0 },
          {   1, 0.7330, 0.6822, -79.1,  0.2, 2.66385, 0, 0, 0, 0, 0 } },
        0.563, 0.126, 2.66385,
        { { 0.296, 0.404, 0.280, 0.353 }, { 0.291, 0.513, 0.799, 0.875 },
          { 0.757, 0.878, 0.280, 0.364 }, { 0.696, 0.887, 0.793, 0.872 } },
        10.5, 1.6, 1.42485, 201.0, 0.225, 1.092, true };
    return room;
}

/** From the map (a finger, a mark on the page) to the room. The two are one but round the pillar: there the map gives way, all of it
 *  on the pillar and nothing from TRACK_AIM_ROUND on, so no place is lost and none is there twice */
inline void trackAimIn(double *x, double *y)
{
    const double ax = (*x - TRACK_AIM_PILLAR_X) * TRACK_AIM_WIDE, ay = (*y - TRACK_AIM_PILLAR_Y) * TRACK_AIM_LONG;
    const double u = std::hypot(ax, ay) / TRACK_AIM_ROUND;
    if (u < 1.0)                                             // (false too for a place that is no number)
    {
        const double w = 1.0 - u * u * (3.0 - 2.0 * u);
        *x += w * (TRACK_AIM_LINE + TRACK_AIM_COLUMN_X / TRACK_AIM_WIDE - TRACK_AIM_PILLAR_X);
        *y += w * (TRACK_AIM_COLUMN_Y / TRACK_AIM_LONG - TRACK_AIM_PILLAR_Y);
    }
}

/** ... and from the room to the map: where a light is drawn */
inline void trackAimOut(double *x, double *y)
{
    const double x1 = *x, y1 = *y;
    for (int k = 0; k < 40; k++)                             // (each round is at least a quarter nearer; far from the pillar the first is it)
    {
        double x2 = *x, y2 = *y;
        trackAimIn(&x2, &y2);
        const double ex = x1 - x2, ey = y1 - y2;
        *x += ex;
        *y += ey;
        if ((std::fabs(ex) < 1e-5 && std::fabs(ey) < 1e-5) || std::isfinite(ex + ey) == false)
            break;
    }
}

inline const TrackAimHead *trackAimHeadIn(const TrackAimRoom &room, int dmx)
{
    for (int i = 0; i < 7; i++)
    {
        if (room.heads[i].dmx == dmx)
            return &room.heads[i];
    }
    return nullptr;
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

/** A person's height under this lamp, in room widths, and the floor in such heights (about 2) */
inline double trackAimDeep(const TrackAimHead &h) { return (h.high - TRACK_AIM_PERSON) / TRACK_AIM_WIDE; }
inline double trackAimFloor(const TrackAimHead &h) { return h.high / (h.high - TRACK_AIM_PERSON); }
/** How high a head hangs, metres (one that this room has not: as most of them) */
inline double trackAimHigh(int dmx)
{
    const TrackAimHead *h = trackAimHead(dmx);
    return h != nullptr ? h->high : 3.2;
}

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

/* TRACK_APP_SHELF_R733: the wine shelf is trackseen.h's (included at the end of this file) */
inline bool trackSeenOff(double *x, double *y);
inline bool trackSeenShelfStops(int dmx, double x, double y);
inline double trackAimOffBall(int dmx, int pan16, int tilt16);
inline double trackSeenHangs(double hx, double hy, double high, double ux, double uy, double sinks);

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

/** Where on the map the light of head `dmx` lands with this pan and tilt: at a person's height, or where a wall or a pillar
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
    double way = o < 89.0 ? trackAimDeep(*h) * std::tan(trackAimRad(o)) : 1e6;
    bool stopped = false;
    int on = -1;
    double edge = 1e6;                                       // the walls
    if (ux > 1e-9 && (1.0 - hx) / ux < edge) edge = (1.0 - hx) / ux;
    if (ux < -1e-9 && (0.0 - hx) / ux < edge) edge = (0.0 - hx) / ux;
    if (uy > 1e-9 && (1.0 - hy) / uy < edge) edge = (1.0 - hy) / uy;
    if (uy < -1e-9 && (0.0 - hy) / uy < edge) edge = (0.0 - hy) / uy;
    for (int i = 0; i < 4; i++)                              // the pillars
    {
        const double hit = trackAimHitsBox(trackAimRoom().pillars[i], hx, hy, ux, uy);
        if (hit >= 0.0 && hit < edge) { edge = hit; on = i; }
    }
    if ((on != 0 || way < edge) && trackAimOffBall(dmx, pan16, tilt16) > 4.0)      // TRACK_APP_SHELF_R733: the wine shelf where it hangs (his own aims at the pillar under it and at the ball are right)
    {
        const double hit = trackSeenHangs(hx, hy, h->high, ux, uy, std::cos(trackAimRad(o)) / std::fmax(1e-6, std::sin(trackAimRad(o))));
        if (hit >= 0.0 && hit < edge) { edge = hit; on = 4; }
    }
    if (edge < 0.0) edge = 0.0;
    if (way > edge) { way = edge; stopped = true; }
    double toX = hx + ux * way, toY = hy + uy * way;
    if (stopped && on == 0)                                  // on the side of the pillar where that is drawn
    {
        toX -= TRACK_AIM_LINE + TRACK_AIM_COLUMN_X / TRACK_AIM_WIDE - TRACK_AIM_PILLAR_X;
        toY -= TRACK_AIM_COLUMN_Y / TRACK_AIM_LONG - TRACK_AIM_PILLAR_Y;
    }
    else
        trackAimOut(&toX, &toY);
    if (x != nullptr) *x = toX;
    if (y != nullptr) *y = toY;
    if (wall != nullptr) *wall = stopped;
    return true;
}

/* Three of them come twice: ...Room() for a place in the room (a figure's), without it for a place on the map (his finger's) */

/** Can this head's light reach the place, or does a pillar or the wine shelf stand between? (a place ON a pillar is reached; one under the shelf counts as
 *  its nearer side) */
inline bool trackAimSeesRoom(int dmx, double x, double y)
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
    return trackSeenShelfStops(dmx, x, y) == false;          // TRACK_APP_SHELF_R733
}

inline bool trackAimSees(int dmx, double x, double y)
{
    trackAimIn(&x, &y);
    return trackAimSeesRoom(dmx, x, y);
}

/** How far (room widths) a head hangs from a place: the nearest two or three go to the finger. < 0: not a head we know */
inline double trackAimAwayRoom(int dmx, double x, double y)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return -1.0;
    return std::hypot(x - h->x - h->dx, (y - h->y - h->dy) * TRACK_AIM_ASPECT);
}

inline double trackAimAway(int dmx, double x, double y)
{
    trackAimIn(&x, &y);
    return trackAimAwayRoom(dmx, x, y);
}

/** Pan and tilt that send head `dmx` to a place, the shortest way from where it is (panNow16 / tiltNow16, under 0 =
 *  not known). Every place has two or three answers (the pan goes round one and a half times, and the tilt over the top
 *  is the other side): the one that is reached first is taken, a little dearer close to an end stop, never past it. A
 *  finger that moves a little keeps the answer it had: any other is half a turn away. Straight under the lamp the
 *  bearing means nothing, so there the pan stays and the tilt does the work. False: a head this room has not. */
inline bool trackAimAtRoom(int dmx, double x, double y, int *pan16, int *tilt16, int panNow16, int tiltNow16,
                           const TrackAimRoom &room = trackAimRoom())
{
    const TrackAimHead *h = trackAimHeadIn(room, dmx);
    if (h == nullptr || std::isfinite(x) == false || std::isfinite(y) == false)
        return false;
    x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x);
    y = y < 0.0 ? 0.0 : (y > 1.0 ? 1.0 : y);
    const double turn = h->turn + h->dTurn, lean = h->lean + h->dLean;
    const double ax = x - h->x - h->dx, ay = (y - h->y - h->dy) * room.aspect;
    const double way = std::hypot(ax, ay);
    const double want = way > 1e-9 ? trackAimDeg(std::atan2(ay, ax)) - turn : 0.0;     // the pan, this side
    const double panNow = panNow16 < 0 ? TRACK_AIM_PAN / 2.0 : panNow16 / 65536.0 * TRACK_AIM_PAN;
    const double range = room.tilt * (1.0 + h->dRange), deep = (h->high - room.person) / room.wide, slack = 0.189 / room.wide;
    const double tiltNow = tiltNow16 < 0 ? 0.0 : (tiltNow16 / 256.0 - 128.0) * range / 256.0;
    // under the lamp the pan may stay behind: whole TRACK_AIM_LAZY (`slack`) at the lamp, nothing from three times that out
    double lazy = slack * (3.0 * slack - way) / (2.0 * slack);
    lazy = lazy < 0.0 ? 0.0 : (lazy > slack ? slack : lazy);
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
            const double tilt = side * trackAimDeg(std::atan(way * std::cos(trackAimRad(pan - whole)) / deep)) + lean;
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

inline bool trackAimAt(int dmx, double x, double y, int *pan16, int *tilt16, int panNow16, int tiltNow16)
{
    trackAimIn(&x, &y);
    trackSeenOff(&x, &y);                                    // TRACK_APP_SHELF_R733: his finger on the shelf: its nearer side
    return trackAimAtRoom(dmx, x, y, pan16, tilt16, panNow16, tiltNow16);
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
    const double ax = (room.ballX - h->x - h->dx) * TRACK_AIM_WIDE, ay = (room.ballY - h->y - h->dy) * TRACK_AIM_LONG, up = room.ballHigh - h->high;
    const double long3 = std::sqrt(ax * ax + ay * ay + up * up), out = std::sin(trackAimRad(o));
    double c = long3 > 1e-6 ? (out * std::cos(trackAimRad(b)) * ax + out * std::sin(trackAimRad(b)) * ay - std::cos(trackAimRad(o)) * up) / long3 : 1.0;
    c = c > 1.0 ? 1.0 : (c < -1.0 ? -1.0 : c);
    return trackAimDeg(std::acos(c));
}

/** SETUP > ROOM > AIM: what he showed for one head, all its points at once (one or two; more are fine). `count` 0 =
 *  RESET, the worked-out aim again. After it trackAimLands() and trackAimAt() go through his points: they turn and lean
 *  the head, and move it a little on the map, each as far as the worked-out aim is unsure of it. A point on a wall or a
 *  pillar tells only the bearing. The best points are half a room width from the lamp or less, and well apart.
 *  False (and nothing changed): an unknown head, or points that no turn and lean can bring together. */
inline bool trackAimSetPoints(int dmx, const TrackAimPoint *shown, int count)
{
    TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr || (count > 0 && shown == nullptr))
        return false;
    if (count <= 0)
    {
        h->dx = h->dy = h->dTurn = h->dLean = h->dRange = 0.0;
        return true;
    }
    if (count > 8)
        count = 8;
    TrackAimPoint points[8];                                 // (the map's; from here on the room's)
    for (int i = 0; i < count; i++)
    {
        points[i] = shown[i];
        trackAimIn(&points[i].x, &points[i].y);
    }
    // place x, place y, turn, lean, tilt range: how unsure the worked-out aim is of each. He has measured the places; what the
    // drawing makes of them is a little more unsure
    const double prior[5] = { 0.15 / TRACK_AIM_WIDE, 0.15 / TRACK_AIM_LONG, 4.0, 2.2, 0.026 };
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
            const double way = std::hypot(ax, ay), off = trackAimDeg(std::atan(way / trackAimDeep(t)));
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

#include "trackseen.h"

#endif // TRACKAIM_H
