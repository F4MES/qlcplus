/*
  Q Light Controller Plus - TRACK
  trackfigures.h

  The moving heads' positions, figures and aim programmes drawn in the ROOM (TRACK_APP_ROOMFIGURES_R712).

  Tobias 12-25: "Nu hvor du kender retningen og placeringen paa alle lamperne lidt bedre ... rette alle de programmer der
  er paa riggen til at passe med det." Until now a figure was pan and tilt: round on paper, but a head that looks almost
  straight down only spins round itself when its pan turns, and seven heads that hang turned differently go seven ways on
  the same pan. Half of the time a beam stood within half a metre of straight under its lamp.

  Here a figure is a shape on the plane trackaim.h aims at (a person's height; on the floor it is the same shape, about twice as
  big): a centre for each head, a size, a phase by where the head hangs. trackAimAt() turns the place into that head's own
  pan and tilt, so a circle is a circle, "left" is left, and the seven make one picture.

  Lengths are ROOM WIDTHS both ways (TRACK_AIM_WIDE metres; y here = the room's y x TRACK_AIM_ASPECT). TRACK_APP_TRUEROOM_R720: they
  are given in metres below, as big as they were; the room is the real one, not the drawing (trackAimIn()). Bearings: 0 to the right,
  90 to the back wall, 180 to the left, 270 to the DJ. Plain C++ without Qt: the simulator's test, the drawing for Tobias
  and the engine use this same file. No state: what moves on from one tick to the next is in trackheads.cpp.
*/

#ifndef TRACKFIGURES_H
#define TRACKFIGURES_H

#include "trackaim.h"

#define TRACK_FIG_HEADS   7
#define TRACK_FIG_METRE   TRACK_AIM_METRE
#define TRACK_FIG_IN(room, metres)  ((metres) / (room).wide)         // so many metres in the widths of the room a plan is reckoned in
#define TRACK_FIG_UNIT    0.02835    // one unit of the engine's figure sizes (sweepReach ...), metres: 2.8 cm
#define TRACK_FIG_CLEAR   0.38       // a figure stays this share of its own size clear of the spot under its lamp ...
#define TRACK_FIG_LEAST   (0.315 * TRACK_FIG_METRE)          // ... and never closer than this: there the pan would have to whip round
#define TRACK_FIG_WALL    (0.315 * TRACK_FIG_METRE)          // from a wall
#define TRACK_FIG_BOOTH   (1.575 * TRACK_FIG_METRE)          // from the wall behind the DJ: no figure over the booth
#define TRACK_FIG_PAN     125.0      // the most a figure may ask of the pan, DMX units a second (a Shark does about 140)
#define TRACK_FIG_TILT    125.0      // ... and of the tilt
#define TRACK_FIG_MID_X   0.500      // the middle of the floor
#define TRACK_FIG_MID_Y   0.375      // (of the depth)
#define TRACK_FIG_FLOOR_X 7.1        // TRACK_APP_SHELF_R733: in the real room the middle of where people are, metres: five to six of the seven see it (0.500 is
#define TRACK_FIG_FLOOR_Y 5.25       // at the wine shelf's side); the sketch keeps the old one, for its beats

/** The shapes, by EFX::Algorithm's own numbers (checked in trackheads.cpp) */
enum TrackFigShape { FigCircle = 0, FigEight, FigLine, FigLine2, FigDiamond, FigSquare, FigSquareChoppy, FigSquareTrue, FigLeaf, FigLissajous };

/** The aim programmes of "AUTO Programs", by name */
enum TrackFigProg { ProgNone = 0, ProgDrift, ProgBreathe, ProgWave, ProgRing, ProgInfinity, ProgBloom, ProgScissor, ProgRipple,
                    ProgBallyhoo, ProgSway, ProgTide, ProgGather, ProgRise };

struct TrackFigPlace { double x, y; };       // room widths

/** One head in a plan. Index = where it hangs from left to right (132 96 41 23 59 179 1) */
struct TrackFigHead
{
    int dmx;                     // 0: not in this group
    double fx, fy;               // under the lamp
    double cx, cy;               // the middle of its figure
    double phase;                // a programme's: how far ahead it is, in rounds
    double floor;                // how much deeper the floor is than the plane: about 2, less under a lamp that hangs high
    bool left;                   // the left side of the room: runs the mirror picture
    double mx, my;               // TRACK_APP_SHELF_R733: the middle of the floor for this head: 96 has its own at the front
};

struct TrackFigPlan
{
    const TrackAimRoom *in = &trackAimRoom();        // the room it is reckoned in: the real one (or trackAimSketch(): only its beats)
    int prog;                    // TrackFigProg, or ProgNone: the engine's figure (a shape) on a position
    double rx, ry;               // half its size, across and along the room
    double push;                 // how far out the heads reach at this ENERGY (1 at 60 %)
    TrackFigHead h[TRACK_FIG_HEADS];
};

inline int trackFigRow(int i)
{
    static const int row[TRACK_FIG_HEADS] = { 132, 96, 41, 23, 59, 179, 1 };
    return i >= 0 && i < TRACK_FIG_HEADS ? row[i] : 0;
}
inline int trackFigIndex(int dmx)
{
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        if (trackFigRow(i) == dmx)
            return i;
    return -1;
}
inline double trackFigBound(double lo, double v, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double trackFigSmooth(double u) { u = trackFigBound(0.0, u, 1.0); return u * u * (3.0 - 2.0 * u); }

/** How far out the heads aim at this slider: 0.80 at 20 %, 1 at 60 %, 1.1 at 80 %, and from 80 % on higher still
 *  ("80 energi skal loefte sig hoejere"): 1.5 at 100 % */
inline double trackFigPush(double fader)
{
    fader = trackFigBound(0.0, fader, 1.0);
    const double base = fader < 0.60 ? 0.70 + 0.50 * fader : 1.0 + 0.50 * (fader - 0.60);
    return base + 2.0 * (fader > 0.80 ? fader - 0.80 : 0.0);
}

/** A point of a shape, -1 .. 1 both ways; `a` 0 .. 1 is the round. As EFX::calculatePoint(), but where that one jumps
 *  (the corners of the two snapping squares, the end of line2) the light travels there */
inline void trackFigShape(int shape, double a, int fx, int fy, double *x, double *y)
{
    a -= std::floor(a);
    const double t = a * 6.283185307179586;
    const double q = a * 4.0;
    const int k = int(q) & 3;
    const double f = q - std::floor(q);
    switch (shape)
    {
    default:
    case FigCircle:  *x = -std::sin(t); *y = std::cos(t); break;
    case FigEight:   *x = -std::sin(2.0 * t); *y = std::cos(t); break;
    case FigLine:    *x = *y = std::cos(t); break;
    case FigLine2:   *x = *y = a < 0.75 ? a / 0.375 - 1.0 : 1.0 - 2.0 * trackFigSmooth((a - 0.75) / 0.25); break;
    case FigDiamond: *x = std::pow(std::sin(t), 3); *y = std::pow(std::cos(t), 3); break;
    case FigLeaf:    *x = -std::pow(std::sin(t), 5); *y = std::cos(t); break;
    case FigSquare:
        *x = k == 0 ? 2.0 * f - 1.0 : (k == 1 ? 1.0 : (k == 2 ? 1.0 - 2.0 * f : -1.0));
        *y = k == 0 ? 1.0 : (k == 1 ? 1.0 - 2.0 * f : (k == 2 ? -1.0 : 2.0 * f - 1.0));
        break;
    case FigSquareTrue:          // corner (1, 1), (1, -1), (-1, -1), (-1, 1), a rest in each
    case FigSquareChoppy:        // the four sides' middles: a snap from one to the next
    {
        static const double tx[4] = { 1, 1, -1, -1 }, ty[4] = { 1, -1, -1, 1 };
        static const double cx[4] = { 1, 0, -1, 0 }, cy[4] = { 0, 1, 0, -1 };
        const double *px = shape == FigSquareTrue ? tx : cx, *py = shape == FigSquareTrue ? ty : cy;
        const double s = trackFigSmooth(f / 0.70);
        const int was = (k + 3) & 3;
        *x = px[was] + (px[k] - px[was]) * s;
        *y = py[was] + (py[k] - py[was]) * s;
        break;
    }
    case FigLissajous: *x = std::sin(fx * t); *y = std::cos(fy * t); break;
    }
}

/** The figure's size in the room from the engine's own width and height: a round or square figure is as deep as it is
 *  wide (on pan and tilt it was drawn flat, because the tilt had less room than the pan) */
inline void trackFigSize(const TrackAimRoom &room, int shape, double width, double height, double *rx, double *ry)
{
    const bool even = shape == FigCircle || shape == FigDiamond || shape == FigSquare || shape == FigSquareTrue || shape == FigSquareChoppy;
    *rx = (even ? 0.5 * (width + height) : width) * TRACK_FIG_IN(room, TRACK_FIG_UNIT);
    *ry = (even ? 0.5 * (width + height) : height) * TRACK_FIG_IN(room, TRACK_FIG_UNIT);
}

/** rotateAndScale(), and the mirror picture for the left side */
inline TrackFigPlace trackFigTurn(double x, double y, double rx, double ry, int rotation, bool mirror)
{
    const double r = trackAimRad(rotation), c = std::cos(r), s = std::sin(r);
    TrackFigPlace p = { x * c * rx + y * s * ry, -x * s * rx + y * c * ry };
    if (mirror)
        p.x = -p.x;
    return p;
}

/** The half of the box a turned figure fills */
inline void trackFigBox(int shape, int rotation, double rx, double ry, double *bx, double *by)
{
    const double c = std::fabs(std::cos(trackAimRad(rotation))), s = std::fabs(std::sin(trackAimRad(rotation)));
    if (shape == FigCircle || shape == FigDiamond || shape == FigLeaf || shape == FigSquareChoppy)
    {
        *bx = std::hypot(c * rx, s * ry); *by = std::hypot(s * rx, c * ry);
        return;
    }
    *bx = c * rx + s * ry; *by = s * rx + c * ry;
}

/** TRACK_APP_SHELF_R733: the middle of the floor as this head sees it (room widths) */
inline void trackFigMiddle(const TrackAimRoom &room, TrackFigHead *h)
{
    double x = TRACK_FIG_FLOOR_X, y = TRACK_FIG_FLOOR_Y;
    if (room.sketch == false)
        trackSeenNearest(h->dmx, &x, &y);
    h->mx = room.sketch ? TRACK_FIG_MID_X : x / room.wide;
    h->my = room.sketch ? TRACK_FIG_MID_Y * room.aspect : y / room.wide;
}

/** ... and the middle of its figure: where that is under the shelf or in a pillar, or the head sees less than a third of the whole round, the
 *  nearest place it does see, where people are; or, where the figure is so big that it would go round its lamp there (the motors could not follow it,
 *  and all seven would draw it smaller), the same distance from the lamp another way. Everything else stays: a beam may sweep over a pillar */
inline void trackFigSeen(const TrackAimRoom &room, TrackFigHead *h, double bx, double by)
{
    if (room.sketch)
        return;
    const double wide = room.wide, edge = TRACK_FIG_IN(room, 1.575) + by, wall = TRACK_FIG_IN(room, 0.315);
    const double ex = bx * (1.0 + TRACK_FIG_CLEAR) + wall, ey = by * (1.0 + TRACK_FIG_CLEAR) + wall;
    const auto sees = [&](double x, double y) {              // of nine places of it; none where its middle may not be
        bool under = trackSeenIn(trackSeenShelf(), x, y / room.aspect);
        for (int i = 0; i < 4; i++)
            under = under || trackSeenIn(room.pillars[i], x, y / room.aspect);
        int n = 0;
        for (int k = 0; k < 9 && under == false; k++)
            n += trackSeen(h->dmx, (x + (k < 8 ? bx * std::cos(k * 0.785398) : 0.0)) * wide, (y + (k < 8 ? by * std::sin(k * 0.785398) : 0.0)) * wide) ? 1 : 0;
        return n;
    };
    const auto clear = [&](double x, double y) { return std::hypot((x - h->fx) / ex, (y - h->fy) / ey) >= 0.93; };
    const int now = sees(h->cx, h->cy);
    if (now >= 3)
        return;
    double u = h->cx * wide, v = h->cy * wide;
    if (trackSeenNearest(h->dmx, &u, &v) == false && clear(u / wide, std::fmax(v / wide, edge)))
    {
        h->cx = u / wide;
        h->cy = std::fmax(v / wide, edge);                   // (never over the booth)
        return;
    }
    const double dist = std::hypot(h->cx - h->fx, h->cy - h->fy), dir = std::atan2(h->cy - h->fy, h->cx - h->fx);
    const double way = trackAimWrap(trackAimDeg(std::atan2(h->my - h->fy, h->mx - h->fx) - dir)) >= 0.0 ? 1.0 : -1.0;
    for (int k = 1; k <= 24; k++)                            // 15 degrees at a time, the way towards the middle of the floor first
    {
        const double a = dir + way * ((k % 2) ? (k + 1) / 2 : -(k / 2)) * 0.261799, x = h->fx + dist * std::cos(a), y = h->fy + dist * std::sin(a);
        if (x - bx < wall || x + bx > 1.0 - wall || y < edge || y + by > room.aspect - wall || clear(x, y) == false || sees(x, y) < 5)
            continue;
        h->cx = x;
        h->cy = y;
        return;
    }
}

/** How deep the walls count: 1 = a person's height, `floor` (trackAimFloor()) = the floor. Up to 60 % ENERGY the light stays on the people and
 *  the floor, from there more and more of it may climb the walls */
inline double trackFigDeep(double floor, double fader) { return floor + ((floor < 1.3 ? floor : 1.3) - floor) * trackFigBound(0.0, (fader - 0.60) / 0.35, 1.0); }

/** The middle of a head's figure: from under the lamp in the direction and distance of its position, further out when the
 *  figure needs it to stay clear of the spot under the lamp, inside the walls and never over the booth. Where that cannot
 *  be, the direction turns towards the middle of the floor until it can. */
inline TrackFigPlace trackFigCentre(const TrackAimRoom &room, double fx, double fy, double dirDeg, double dist, double bx, double by, double deep,
                                    double mx, double my)
{
    const double wall = TRACK_FIG_IN(room, 0.315), edge = TRACK_FIG_IN(room, 1.575), nearest = TRACK_FIG_IN(room, 0.315);      // TRACK_FIG_WALL, _BOOTH, _LEAST
    // the walls as they are at `deep` heights under the lamp, brought up to a person's height
    const double lx = (fx > wall ? fx + (wall - fx) / deep : wall) + bx, hx = fx + (1.0 - wall - fx) / deep - bx;
    const double ly = edge + by, hy = fy + (room.aspect - wall - fy) / deep - by;
    const double ex = bx * (1.0 + TRACK_FIG_CLEAR) + nearest, ey = by * (1.0 + TRACK_FIG_CLEAR) + nearest;
    const double toMid = trackAimDeg(std::atan2(my - fy, mx - fx));
    const double way = trackAimWrap(toMid - dirDeg) >= 0.0 ? 1.0 : -1.0;
    TrackFigPlace best = { fx, fy };
    double least = -1.0;
    for (int k = 0; k <= 24; k++)                            // 15 degrees at a time, the near way round first
    {
        const double turn = way * ((k % 2) ? (k + 1) / 2 : -(k / 2)) * 15.0;
        const double a = trackAimRad(dirDeg + turn);
        const double ux = std::cos(a), uy = std::sin(a);
        const double need = 1.0 / std::hypot(ux / ex, uy / ey);
        const double d = dist > need ? dist : need;
        TrackFigPlace p = { lx < hx ? trackFigBound(lx, fx + ux * d, hx) : 0.5, ly < hy ? trackFigBound(ly, fy + uy * d, hy) : room.sketch ? 0.5 * (ly + hy) : ly };        // (no room for all of it: the booth first)
        const double clear = std::hypot((p.x - fx) / ex, (p.y - fy) / ey);
        if (clear >= 0.93)
            return p;
        if (clear > least) { least = clear; best = p; }
    }
    return best;
}

/** The engine's twenty positions in the room: the way head `i` (from the left) leans, and how far at 60 % ENERGY.
 *  False: not one of ours */
inline bool trackFigPosition(const TrackAimRoom &room, const char *name, int i, double fx, double fy, double push, double *dirDeg, double *dist, double mx, double my)
{
    auto is = [name](const char *n) { int k = 0; while (n[k] != 0 && n[k] == name[k]) k++; return n[k] == 0 && name[k] == 0; };
    const double r = i - 3.0, m = TRACK_FIG_IN(room, 1.0);
    const double toMid = trackAimDeg(std::atan2(my - fy, mx - fx));
    const double mid = std::hypot(my - fy, mx - fx);
    double d = toMid, l = 0.0;
    if (is("Center"))           { d = toMid; l = 0.0; }                                       // straight down
    else if (is("Floor"))       { d = toMid; l = 0.6 * m; }                                   // a little in over the floor
    else if (is("Fan"))         { d = 90.0 - 15.0 * r; l = 1.3 * m; }                         // open towards the back wall
    else if (is("Wide Fan"))    { d = 90.0 - 27.0 * r; l = 1.4 * m; }
    else if (is("Fan High"))    { d = 90.0 - 18.0 * r; l = 2.4 * m; }
    else if (is("Fan Low"))     { d = -90.0 + 15.0 * r; l = 1.2 * m; }                        // open towards the DJ
    else if (is("Cross"))       { d = 90.0 + 18.0 * r; l = 1.6 * m; }                         // the beams cross over the floor
    else if (is("Tight Cross")) { d = 90.0 + 9.0 * r; l = 1.3 * m; }
    else if (is("Cross Low"))   { d = -90.0 - 18.0 * r; l = 1.3 * m; }
    else if (is("Cross Zig"))   { d = 90.0 + 15.0 * r; l = ((i % 2) ? 2.2 : 1.0) * m; }
    else if (is("High"))        { d = 90.0 - 6.0 * r; l = 2.6 * m; }                          // far out, towards the back wall
    else if (is("Wall"))        { d = 90.0; l = 2.2 * m; }                                    // seven beams side by side
    else if (is("Low"))         { d = -90.0 + 9.0 * r; l = 1.4 * m; }
    else if (is("Left"))        { d = 180.0; l = 1.5 * m; }
    else if (is("Right"))       { d = 0.0; l = 1.5 * m; }
    else if (is("Split"))       { d = i < 4 ? 150.0 : 30.0; l = 1.5 * m; }                    // the two sides apart
    else if (is("Zigzag"))      { d = (i % 2) ? 90.0 : -90.0; l = 1.3 * m; }                  // every other the other way
    else if (is("Wave"))        { d = r < 0.0 ? -90.0 : 90.0; l = std::fabs(r) / 3.0 * 1.8 * m; }
    else if (is("Wide Wave"))   { d = 90.0 - 22.0 * r; l = (1.4 - 0.28 * r) * m; }
    else if (is("Converge"))    { d = toMid; l = 3.2 * m; if (l * push > mid) l = mid / push; }   // all on one spot
    else return false;
    *dirDeg = d;
    *dist = l * push;
    return true;
}

/** A plan for the engine's figure on one of its positions. `width`, `height`: the engine's units (0, 0: no figure).
 *  dx, dy: its little shift of the aim, out: how much further out the melody lifts it, in the same units. Only heads with
 *  h[i].dmx set are planned. */
inline bool trackFigPlanAim(TrackFigPlan *p, const char *position, int shape, double width, double height, int rotation,
                            double dx, double dy, double out, double fader)
{
    const TrackAimRoom &room = *p->in;
    const double unit = TRACK_FIG_IN(room, TRACK_FIG_UNIT);
    p->prog = ProgNone;
    p->push = trackFigPush(fader);
    p->rx = p->ry = 0.0;
    double bx = 0.0, by = 0.0;
    if (width > 0.0 || height > 0.0)
    {
        trackFigSize(room, shape, width, height, &p->rx, &p->ry);
        trackFigBox(shape, rotation, p->rx, p->ry, &bx, &by);
    }
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        TrackFigHead &h = p->h[i];
        const TrackAimHead *a = h.dmx > 0 ? trackAimHeadIn(room, h.dmx) : nullptr;
        if (a == nullptr) { h.dmx = 0; continue; }
        h.fx = a->x + a->dx; h.fy = (a->y + a->dy) * room.aspect; h.floor = a->high / (a->high - room.person);
        h.left = h.fx < 0.5;
        trackFigMiddle(room, &h);
        h.phase = 0.0;
        double dir = 0.0, dist = 0.0;
        if (trackFigPosition(room, position, i, h.fx, h.fy, p->push, &dir, &dist, h.mx, h.my) == false)
            return false;
        if (bx <= 0.0 && by <= 0.0 && dist <= 0.0) { h.cx = h.fx; h.cy = h.fy; continue; }     // straight down is straight down
        dist += out * unit;
        TrackFigPlace c = trackFigCentre(room, h.fx, h.fy, dir, dist > 0.0 ? dist : 0.0, bx, by, trackFigDeep(h.floor, fader), h.mx, h.my);
        h.cx = c.x + (bx > 0.0 || by > 0.0 ? dx * unit : 0.0);
        h.cy = c.y + (bx > 0.0 || by > 0.0 ? dy * unit : 0.0);
        trackFigSeen(room, &h, bx, by);
    }
    return true;
}

/** How big an aim programme is at this ENERGY: 0.78 at 35 %, 1 at 60 %, 1.3 at 100 % */
inline double trackFigGrow(double fader) { fader = trackFigBound(0.0, fader, 1.0); return fader < 0.6 ? 0.47 + 0.88 * fader : 1.0 + 0.75 * (fader - 0.6); }

/** A plan for one of the aim programmes */
inline bool trackFigPlanProg(TrackFigPlan *p, int prog, double fader)
{
    const TrackAimRoom &room = *p->in;
    p->prog = prog;
    p->push = trackFigPush(fader);
    const double m = TRACK_FIG_IN(room, 1.0), g = trackFigGrow(fader);
    double rx = 0.0, ry = 0.0, lean = 0.0, dir = 90.0;
    switch (prog)
    {
    case ProgDrift:    rx = 1.7; lean = 1.0; break;                   // all seven slowly from side to side
    case ProgSway:     rx = 1.5; lean = 1.0; break;
    case ProgBreathe:  break;                                         // in towards the middle of the floor and home again
    case ProgWave:     rx = 1.6; ry = 0.7; lean = 1.1; break;         // a flat round that runs through the row
    case ProgRing:     rx = ry = 1.25; lean = 1.2; break;             // seven circles, each a seventh further on
    case ProgInfinity: rx = 1.8; ry = 0.75; lean = 1.2; break;        // a lying eight, the two sides each other's mirror
    case ProgBloom:    break;                                         // from the middle and out, and in again
    case ProgScissor:  rx = 2.0; lean = 1.2; break;                   // the two sides against each other
    case ProgRipple:   ry = 2.0; break;                               // to the DJ and away, rolling through the room
    case ProgTide:     ry = 1.5; break;
    case ProgBallyhoo: rx = ry = 2.3; lean = 1.4; break;
    case ProgGather:                                                  // a build: from far apart to one spot
    case ProgRise:     break;                                         // a build: from the floor up to the back wall
    default: return false;
    }
    p->rx = rx * g * m; p->ry = ry * g * m;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        TrackFigHead &h = p->h[i];
        const TrackAimHead *a = h.dmx > 0 ? trackAimHeadIn(room, h.dmx) : nullptr;
        if (a == nullptr) { h.dmx = 0; continue; }
        h.fx = a->x + a->dx; h.fy = (a->y + a->dy) * room.aspect; h.floor = a->high / (a->high - room.person);
        h.left = h.fx < 0.5;
        trackFigMiddle(room, &h);
        h.phase = 0.0;
        double d = dir;
        if (prog == ProgWave || prog == ProgRing) h.phase = i / 7.0;
        else if (prog == ProgBallyhoo) h.phase = i * 3 / 7.0;
        else if (prog == ProgRipple || prog == ProgTide)
        {
            h.phase = -(h.fy - room.first) / (room.last - room.first) * (prog == ProgRipple ? 0.75 : 0.50);     // by the way from the DJ
            d = h.left ? 0.0 : 180.0; lean = 0.9;                                                // beside the lamp, on its inner side
        }
        if (p->rx <= 0.0 && p->ry <= 0.0)
        {
            h.cx = h.fx; h.cy = h.fy;
            if (prog == ProgRise && room.sketch == false)    // TRACK_APP_SHELF_R733: it goes past the pillar before it, not up it
            {
                double x = h.fx * room.wide, y = trackFigBound(0.0, h.fy + 3.4 * p->push * m, room.aspect - TRACK_FIG_IN(room, 0.315)) * room.wide;
                trackSeenNearest(h.dmx, &x, &y);
                h.cx = x / room.wide;
            }
            continue;
        }
        const TrackFigPlace c = trackFigCentre(room, h.fx, h.fy, d, lean * p->push * m, p->rx, p->ry, trackFigDeep(h.floor, fader), h.mx, h.my);
        h.cx = c.x; h.cy = c.y;
        trackFigSeen(room, &h, p->rx, p->ry);
    }
    return true;
}

/** Where head `i` of a programme's plan looks at `phase` rounds (a build's climb: 0 .. 1 once); `size` = trackFigFit()'s */
inline TrackFigPlace trackFigProgAt(const TrackFigPlan &p, int i, double phase, double size)
{
    const TrackAimRoom &room = *p.in;
    const TrackFigHead &h = p.h[i];
    const double m = TRACK_FIG_IN(room, 1.0), two = 6.283185307179586, wall = TRACK_FIG_IN(room, 0.315), edge = TRACK_FIG_IN(room, 1.575);
    const double toMid = std::atan2(h.my - h.fy, h.mx - h.fx);
    const double mid = std::hypot(h.my - h.fy, h.mx - h.fx);
    const double g = p.rx > 0.0 ? 1.0 : p.push;
    const double a = (phase + h.phase) * two;
    double x = h.cx, y = h.cy;
    // along the line through the lamp and the middle of the floor: + in, - out until the wall, where the light waits
    auto along = [&](double in) {
        const double ux = std::cos(toMid), uy = std::sin(toMid);
        double out = 10.0;
        if (ux > 1e-6) out = (h.fx - wall) / ux;
        else if (ux < -1e-6) out = (h.fx - 1.0 + wall) / ux;
        const double oy = uy > 1e-6 ? (h.fy - edge) / uy : (uy < -1e-6 ? (h.fy - room.aspect + wall) / uy : 10.0);
        out = oy < out ? oy : out;
        in = in < 0.0 && in < -(out > 0.0 ? out : 0.0) ? -(out > 0.0 ? out : 0.0) : in;
        x = h.fx + ux * in; y = h.fy + uy * in;
    };
    switch (p.prog)
    {
    case ProgDrift:
    case ProgSway:     x += size * p.rx * std::sin(a); break;
    case ProgScissor:  x += size * p.rx * std::sin(a) * (h.left ? 1.0 : -1.0); break;
    case ProgBreathe:  along(size * (0.25 + 1.75 * 0.5 * (1.0 - std::cos(a))) * g * m); break;
    case ProgWave:
    case ProgRing:     x += size * p.rx * std::sin(a); y += size * p.ry * std::cos(a); break;
    case ProgInfinity: x += size * p.rx * std::sin(a) * (h.left ? -1.0 : 1.0); y += size * p.ry * std::sin(2.0 * a); break;
    case ProgBloom:    along(size * (0.2 + 1.8 * std::cos(a)) * g * m); break;
    case ProgRipple:
    case ProgTide:     y += size * p.ry * std::sin(a); break;
    case ProgBallyhoo: x += size * p.rx * std::sin(a) * (h.left ? 1.0 : -1.0); y += size * p.ry * std::sin(2.0 * a + 0.9 * i); break;
    case ProgGather:
    {
        const double u = trackFigBound(0.0, phase, 1.0);
        const double most = 3.4 * g * m < mid ? 3.4 * g * m : mid;
        along(size * (-1.8 * g * m * (1.0 - u) + most * u));
        break;
    }
    case ProgRise:
    {
        const double u = trackFigBound(0.0, phase, 1.0);
        y = trackFigBound(0.0, h.fy + size * (0.2 + 3.2 * u) * g * m, room.aspect - wall);
        x = h.fx + (h.cx - h.fx) * trackFigBound(0.0, (0.2 + 3.2 * u) / 3.4, 1.0);       // (TRACK_APP_SHELF_R733; h.cx = h.fx but for one that has a pillar before it)
        break;
    }
    default: break;
    }
    TrackFigPlace out = { x, y };
    return out;
}

/** Where head `i` of an aim plan looks: its figure's own round (0 .. 1), the size now (engine units; it grows in at a
 *  start and with ENERGY) */
inline TrackFigPlace trackFigAimAt(const TrackFigPlan &p, int i, int shape, double round, int rotation, int fx, int fy,
                                   double width, double height, bool mirror, double size)
{
    double x = 0.0, y = 0.0, rx = 0.0, ry = 0.0;
    trackFigShape(shape, round, fx, fy, &x, &y);
    trackFigSize(*p.in, shape, width, height, &rx, &ry);
    TrackFigPlace d = trackFigTurn(x, y, rx * size, ry * size, rotation, mirror && p.h[i].left);
    d.x += p.h[i].cx; d.y += p.h[i].cy;
    return d;
}

/** A place in room widths (the real room's) to pan and tilt (16 bit) */
inline bool trackFigTo(int dmx, const TrackFigPlace &at, int *pan16, int *tilt16, int panNow, int tiltNow, const TrackAimRoom &room = trackAimRoom())
{
    return trackAimAtRoom(dmx, at.x, at.y / room.aspect, pan16, tilt16, panNow, tiltNow, room);
}

/** The way a head turns for a new picture. Every place can be reached by two or more pans (and the tilt over the top); from
 *  pan to pan the nearest would walk it to an end stop during a night, and there it would have to swing all the way back
 *  with the lamp lit. So of those that keep TRACK_FIG_FREE degrees to both stops - no figure swings further than that to
 *  either side of its middle - the nearest is taken. `at` = the middle of the picture; for trackFigTo()'s panNow, tiltNow */
#define TRACK_FIG_FREE    85.0
inline bool trackFigSide(int dmx, const TrackFigPlace &at, double panNow, double tiltNow, int *pan16, int *tilt16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    const double ax = at.x - h->x - h->dx, ay = at.y - (h->y + h->dy) * TRACK_AIM_ASPECT, way = std::hypot(ax, ay);
    const double range = trackAimRange(*h), now = panNow / 65536.0 * TRACK_AIM_PAN, tNow = (tiltNow / 256.0 - 128.0) * range / 256.0;
    const double off = trackAimDeg(std::atan(way / trackAimDeep(*h)));
    double best = 1e9;
    for (int side = 1; side >= -1; side -= 2)
    {
        for (int k = -2; k <= 3; k++)
        {
            double pan = way > TRACK_FIG_LEAST ? trackAimDeg(std::atan2(ay, ax)) - h->turn - h->dTurn + (side < 0 ? 180.0 : 0.0) + 360.0 * k
                                               : trackFigBound(TRACK_FIG_FREE, now, TRACK_AIM_PAN - TRACK_FIG_FREE);     // under the lamp any pan will do
            if (pan < TRACK_FIG_FREE || pan > TRACK_AIM_PAN - TRACK_FIG_FREE)
                continue;
            const double tilt = side * off + h->lean + h->dLean;
            const double p = std::fabs(pan - now), t = std::fabs(tilt - tNow), cost = p > t ? p + 0.2 * t : t + 0.2 * p;
            if (cost < best)
            {
                best = cost;
                *pan16 = int(std::lround(pan / TRACK_AIM_PAN * 65536.0));
                *tilt16 = int(std::lround(trackFigBound(0.0, (tilt * 256.0 / range + 128.0) * 256.0, 65535.0)));
            }
        }
    }
    return best < 1e9;
}

/** How much of a figure's size the motors can follow (0.25 .. 1): the round is walked for every head, and where the pan or
 *  the tilt would have to go faster than TRACK_FIG_PAN / TRACK_FIG_TILT the whole figure is drawn smaller for all seven
 *  heads. `at(i, a, size)` = where head i looks at round a; `seconds` = one round (of a climb: the whole way). */
template <typename At> inline double trackFigFit(const TrackFigPlan &p, double seconds, bool climb, At at)
{
    if (seconds <= 0.05)
        return 1.0;
    double size = 1.0;
    for (int pass = 0; pass < 8; pass++)
    {
        const int n = 120;
        double most = 0.0;
        bool turns = false;                                  // the pan has to go round: a little smaller and it need not
        for (int i = 0; i < TRACK_FIG_HEADS; i++)
        {
            if (p.h[i].dmx <= 0)
                continue;
            int pan = -1, tilt = -1, p0 = -1, t0 = -1;       // (a climb begins under the lamp, already turned the way it goes)
            trackFigTo(p.h[i].dmx, at(i, 0.45, size), &p0, &t0, -1, -1, *p.in);
            trackFigTo(p.h[i].dmx, at(i, 0.0, size), &pan, &tilt, p0, t0, *p.in);
            for (int k = 1; k <= (climb ? n : 2 * n); k++)   // twice round: the first only finds the side it runs on
            {
                int p1 = pan, t1 = tilt;
                trackFigTo(p.h[i].dmx, at(i, double(k) / n, size), &p1, &t1, pan, tilt, *p.in);
                if (climb || k > n)
                {
                    const double dt = seconds / n;
                    const double v = std::fabs(p1 - pan) / 256.0 / dt / TRACK_FIG_PAN, w = std::fabs(t1 - tilt) / 256.0 / dt / TRACK_FIG_TILT;
                    if (v > most) most = v;
                    if (std::fabs(p1 - pan) > 64.0 * 256.0) turns = true;
                    if (w > most) most = w;
                }
                pan = p1; tilt = t1;
            }
        }
        if (most <= 1.02)
            break;
        size *= turns ? 0.88 : trackFigBound(0.5, 0.97 / most, 0.97);
        if (size <= 0.25)
            return 0.25;
    }
    return size;
}

/* ---- how fast ----
 * Tobias 12-25: "synes farten foer var god", and "der maa du kunne maale, ved mere bevaegelse, saa det passer nogenlunde".
 * So the light goes over the floor as fast as it did, and a bigger picture takes more beats. "Before" is measured: the ten
 * figures on the twenty positions as they were on pan and tilt, the median of their way (model/speed.py of round 21). And:
 * full speed only at 100 % ENERGY, 80 % of it from 90 to 99 ("ellers bliver det for vildt"). Metres on the floor, a beat. */
inline double trackFigTable(const double *at, const double *v, int n, double x)
{
    for (int i = 1; i < n; i++)
        if (x < at[i])
            return x <= at[0] ? v[0] : v[i - 1] + (v[i] - v[i - 1]) * (x - at[i - 1]) / (at[i] - at[i - 1]);
    return v[n - 1];
}
/** Metres a beat at this slider: 0 a break, 1 a groove or a build, 2 a drop. As it was until R723 */
inline double trackFigPaced(int tier, double fader)
{
    static const double at[10] = { 0.05, 0.20, 0.35, 0.50, 0.60, 0.75, 0.80, 0.90, 0.995, 0.9951 };
    static const double v[3][10] = { { 0.049, 0.062, 0.079, 0.107, 0.129, 0.171, 0.189, 0.247, 0.247, 0.309 },
                                     { 0.202, 0.270, 0.354, 0.503, 0.779, 1.278, 1.438, 2.510, 2.510, 3.138 },
                                     { 0.169, 0.295, 0.449, 0.588, 0.955, 1.555, 1.829, 2.510, 2.510, 3.138 } };
    return trackFigTable(at, v[tier < 0 ? 1 : (tier > 2 ? 2 : tier)], 10, fader);
}
/** TRACK_APP_HEADSPACE_R723 (Tobias at the rig, 12-26: "lidt mere bevaegelse paa movingheads i de lavere energier, de er meget langsomme. Taenker
 *  de skal koere op til 100% paa 100% energi"): how many times quicker than that. A groove went at 11 % of the top pace at 35 on the slider, 16 %
 *  at 50 and 41 % at 75: now 24, 33 and 51 %. From 90 on grooves and drops are as they were (80 % of the top until 99), a break is quicker
 *  all the way and still the slowest */
inline double trackFigQuick(int tier, double fader)
{
    static const double at[9] = { 0.05, 0.20, 0.35, 0.50, 0.60, 0.75, 0.80, 0.90, 1.0 };
    static const double v[3][9] = { { 2.90, 2.75, 2.65, 2.40, 2.30, 2.10, 2.00, 1.80, 1.80 },
                                    { 2.10, 2.15, 2.15, 2.10, 1.65, 1.25, 1.20, 1.00, 1.00 },
                                    { 2.50, 2.15, 2.05, 2.00, 1.50, 1.15, 1.05, 1.00, 1.00 } };
    return trackFigTable(at, v[tier < 0 ? 1 : (tier > 2 ? 2 : tier)], 9, fader);
}
inline double trackFigPace(int tier, double fader) { return trackFigPaced(tier, fader) * trackFigQuick(tier, fader); }
/** The engine's own figures: how much of the pace they had is right now (80 % of the top from 90 to 99 %), and how much
 *  quicker the top is than here */
inline double trackFigHold(int tier, double fader)
{
    static const double at[5] = { 0.90, 0.95, 0.99, 0.995, 0.9951 };
    static const double v[3][5] = { { 1.0, 0.929, 0.823, 0.80, 1.0 }, { 1.0, 0.984, 0.817, 0.80, 1.0 }, { 1.0, 0.860, 0.808, 0.80, 1.0 } };
    return trackFigTable(at, v[tier < 0 ? 1 : (tier > 2 ? 2 : tier)], 5, fader);
}
inline double trackFigTop(int tier, double fader)
{
    static const double at[5] = { 0.80, 0.90, 0.95, 0.99, 1.0 };
    static const double v[3][5] = { { 1.63, 1.33, 1.16, 1.03, 1.0 }, { 2.18, 1.48, 1.23, 1.02, 1.0 }, { 1.72, 1.30, 1.08, 1.01, 1.0 } };
    return trackFigTable(at, v[tier < 0 ? 1 : (tier > 2 ? 2 : tier)], 5, fader);
}
/** The way (metres) one round of a figure of this size took the light until today: the median of the shapes, 8 % at most beside it */
inline double trackFigWas(double width, double height)
{
    const double w = std::log(trackFigBound(8.0, width, 127.0)), h = std::log(trackFigBound(8.0, height, 60.0));
    return std::exp(-1.0414 + 0.7940 * w - 0.2093 * h + 0.0419 * w * w + 0.2709 * h * h - 0.2044 * w * h);
}
/** The way (metres) one round of a plan takes it now: the middle one of the heads, on the floor or until a wall */
template <typename At> inline double trackFigWay(const TrackFigPlan &p, At at, double size = 1.0)
{
    double way[TRACK_FIG_HEADS];
    int n = 0;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const TrackFigHead &h = p.h[i];
        if (h.dmx <= 0)
            continue;
        auto floor = [&](double a) {
            const TrackFigPlace q = at(i, a, size);
            const double dx = (q.x - h.fx) * h.floor, dy = (q.y - h.fy) * h.floor;
            double t = 1.0;
            if (h.fx + dx > 1.0) t = trackFigBound(0.0, (1.0 - h.fx) / dx, t);
            if (h.fx + dx < 0.0) t = trackFigBound(0.0, -h.fx / dx, t);
            if (h.fy + dy > p.in->aspect) t = trackFigBound(0.0, (p.in->aspect - h.fy) / dy, t);
            if (h.fy + dy < 0.0) t = trackFigBound(0.0, -h.fy / dy, t);
            const TrackFigPlace f = { h.fx + dx * t, h.fy + dy * t };
            return f;
        };
        TrackFigPlace was = floor(0.0);
        double sum = 0.0;
        for (int k = 1; k <= 72; k++)
        {
            const TrackFigPlace now = floor(k / 72.0);
            sum += std::hypot(now.x - was.x, now.y - was.y);
            was = now;
        }
        int j = n++;
        for (; j > 0 && way[j - 1] > sum; j--) way[j] = way[j - 1];
        way[j] = sum;
    }
    return n > 0 ? way[n / 2] * p.in->wide : 0.0;
}
/** Whole beats for a round: bars and phrases (a phrase is taken when it is about as near); never under `least` */
inline int trackFigLength(double want, double least)
{
    static const int len[] = { 4, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256 };
    int best = 256;
    double near0 = 1e9;
    for (int n : len)
    {
        const double d = std::fabs(std::log(n / (want > 0.1 ? want : 0.1))) + (n % 3 == 0 ? 0.06 : 0.0);
        if (n >= least && d < near0) { near0 = d; best = n; }
    }
    return best;
}
/** How far a choice is from what it should be: its pace against the wanted one, and (less dear) its size against the whole */
inline double trackFigOff(double pace, double size)
{
    return std::fabs(std::log(pace > 0.01 ? pace : 0.01)) + 0.4 * std::fabs(std::log(size > 0.01 ? size : 0.01));
}
/** The beats of a round for the engine's figure in this plan (p.in = &trackAimSketch(): as many as before R720). `raw`: what the engine gives it, with SPEED, the build's hurry
 *  and the drop's character in it; `was`: what it has now (0 a new one), kept while it is near enough, so that a slider that
 *  trembles changes nothing */
template <typename At> inline int trackFigRound(const TrackFigPlan &p, double raw, double width, double height, int tier, double fader,
                                                double beatMs, int was, At at)
{
    const double way = trackFigWay(p, at), today = trackFigWas(width, height);
    if (way <= 0.05 || raw <= 0.0)
        return int(raw + 0.5);
    const double want = raw * way / today / trackFigHold(tier, fader) / trackFigQuick(tier, fader);
    auto fits = [&](int n) { return trackFigFit(p, n * beatMs / 1000.0, false, at); };
    auto choose = [&](double beats, double least, int stay) {
        const int n = trackFigLength(beats, least);
        double part = fits(n);
        if (part >= 0.85)
            return n;
        // what the motors cannot follow: a little longer or a little smaller, whichever stays nearest to the pace and the size
        int best = n;
        double cost = trackFigOff(beats / n * trackFigWay(p, at, part) / way, part);
        for (int m = n + 4; m <= 4 * n && m <= 256; m = trackFigLength(m + 1, m + 1))
        {
            part = fits(m);
            const double c = trackFigOff(beats / m * trackFigWay(p, at, part) / way, part) - (m == stay ? 0.12 : 0.0);
            if (c < cost) { cost = c; best = m; }
            if (part >= 0.97 || m >= 256)                        // (256 is the longest there is: trackFigLength() gives it again for ever)
                break;
        }
        return best;
    };
    double least = 0.0;
    if (fader >= 0.80 && fader < 0.995)                      // the top is kept for 100 % (1.04: never its length by a hair)
        least = 1.2 * choose(1.04 * raw * way / today / trackFigTop(tier, fader) / trackFigQuick(tier, 1.0), 0.0, 0);
    if (was > 0 && was >= least && std::fabs(std::log(was / want)) < 0.24 && fits(was) >= 0.85)
        return was;
    return choose(want, least, was);
}
/** An aim programme's steps: how many in a round, its section */
inline int trackFigSteps(int prog) { return prog == ProgBloom ? 6 : (prog == ProgBreathe || prog == ProgScissor ? 4 : (prog == ProgGather || prog == ProgRise ? 7 : 8)); }
inline int trackFigTier(int prog)
{
    return prog == ProgDrift || prog == ProgBreathe ? 0 : (prog == ProgBloom || prog == ProgScissor || prog == ProgRipple || prog == ProgBallyhoo ? 2 : 1);
}
/** How much of itself a picture is drawn so that its way is `want` metres; never under half. (A light that waits at a wall
 *  has a way that does not shrink with the picture: so it is measured once more) */
template <typename Way> inline double trackFigPart(double want, double whole, Way way)
{
    const double part = trackFigBound(0.5, want / whole, 1.0);
    return part > 0.5 && part < 1.0 ? trackFigBound(0.5, part * want / way(part), 1.0) : part;
}
/** An aim programme's beats a step - 1, 2, 4 ... 32, so that it ends on the phrase - and in `size` how much of itself it is
 *  drawn, for the pace between two such steps. drawn > 0: a climb, whose top has to land on the drop: it keeps its step */
inline int trackFigStep(int prog, double fader, double beatMs, int drawn, double *size)
{
    TrackFigPlan p;
    p.in = &trackAimSketch();                                // TRACK_APP_TRUEROOM_R720: as many beats as before
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
        p.h[i].dmx = trackFigRow(i);
    *size = 1.0;
    if (trackFigPlanProg(&p, prog, fader) == false)
        return drawn > 0 ? drawn : 2;
    auto at = [&](int i, double a, double part) { return trackFigProgAt(p, i, a, part); };
    const double way = trackFigWay(p, at), n = trackFigSteps(prog);
    double pace = trackFigPace(trackFigTier(prog), fader);   // metres a beat
    if (drawn > 0)
    {
        *size = trackFigPart(pace * n * drawn, way, [&](double part) { return trackFigWay(p, at, part); });
        return drawn;
    }
    if (fader >= 0.60 && fader < 0.995)
    {
        double top = 1.0;                                    // never over 80 % of what it really does at 100 %
        const int step = trackFigStep(prog, 1.0, beatMs, 0, &top);
        TrackFigPlan q = p;
        trackFigPlanProg(&q, prog, 1.0);
        auto at1 = [&](int i, double a, double part) { return trackFigProgAt(q, i, a, part); };
        const double fits = trackFigFit(q, n * step * beatMs / 1000.0, false, at1);
        const double most = 0.8 * trackFigWay(q, at1, fits < top ? fits : top) / (n * step);
        if (most < pace)
            pace = most;
    }
    int best = 32;
    double cost = 1e9;
    for (int step = 1; step <= 32; step *= 2)
    {
        const double full = trackFigPart(pace * n * step, way, [&](double part) { return trackFigWay(p, at, part); });
        if (trackFigOff(trackFigWay(p, at, full) / (n * step) / pace, full) >= cost)
            continue;                                        // at its best it is no better: nothing to ask the motors
        const double fits = trackFigFit(p, n * step * beatMs / 1000.0, false, at);
        const double real = fits < full ? fits : full, c = trackFigOff(trackFigWay(p, at, real) / (n * step) / pace, real);
        if (c < cost) { cost = c; best = step; *size = full; }
        if (full >= 1.0 && fits >= 1.0)
            break;                                           // from here on it only gets slower
    }
    return best;
}

#endif // TRACKFIGURES_H
