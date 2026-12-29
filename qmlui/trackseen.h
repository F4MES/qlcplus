/*
  Q Light Controller Plus - TRACK
  trackseen.h

  What stands in the way of a moving head's light: the wine shelf and the four pillars (TRACK_APP_SHELF_R733).

  Tobias 12-29: "husk at movingheads ikke kan lyse igennem vinreolen", "ca. 2.5 meter loeftet over gulvet ... derfra ca. 60-80 cm hvor der er
  blokeret i hoejden ... vi [kan] godt gaa ud fra der er helt blokeret, da der alligevel aldrig er nogen under der danser. Folk er primaert under
  strobe-lamperne og danser i rummet", "Den maa/kan dog godt lyse PAA soejlerne f.eks. hvis de svinger og i almindelige bevaegelser. Det er primaert
  hvor den skal foelge fingeren osv."

    STRICT  what follows his finger, and heads that meet in one place or stand still on places: a head that does not see the place is not sent
            there. Another takes over (trackSeen()), or it takes the nearest place it does see, where people are, lit (trackSeenNearest())
    LOOSE   everything on the move: a beam may sweep over a pillar or the shelf. Only the middle is where people are

  For aiming the shelf counts from floor to ceiling; for the ROOM drawing it hangs where it hangs (trackSeenHangs()). HIS OWN aims are right whatever the
  map says: a place on the pillar under the shelf's end (PILLAR) is always seen past the shelf.

  Places are metres here (x from the left wall, y from the DJ's wall) unless it says share: 0 .. 1 of the room, as trackaim.h. Plain C++, no Qt, no
  state. trackaim.h includes this at its end, so either may be included first.
*/

#ifndef TRACKSEEN_H
#define TRACKSEEN_H

#include <cmath>

#include "trackaim.h"

/* the shelf: his drawing's place (TrackEngine::roomShape(): 0.230 .. 0.417, 0.352 .. 0.799), shares of the room; its height, metres */
#define TRACK_AIM_SHELF_X0    0.230
#define TRACK_AIM_SHELF_X1    0.417
#define TRACK_AIM_SHELF_Y0    0.352
#define TRACK_AIM_SHELF_Y1    0.799
#define TRACK_AIM_SHELF_LOW   2.5
#define TRACK_AIM_SHELF_HIGH  3.2
#define TRACK_SEEN_CLEAR      0.25       // metres kept from the shelf's side and from a pillar by a place that is chosen here
#define TRACK_SEEN_BEAM       0.12       // ... and half a beam: so far a chosen beam goes by them
/* where people are, metres: the big floor to the right of the shelf, and the front by the DJ */
#define TRACK_SEEN_LEFT       4.95
#define TRACK_SEEN_RIGHT      10.6
#define TRACK_SEEN_FRONT      1.6
#define TRACK_SEEN_REAR       12.8
#define TRACK_SEEN_FRONT_LEFT 2.2        // the front reaches this far left ...
#define TRACK_SEEN_FRONT_REAR 4.5        // ... and this far into the room

inline const double *trackSeenShelf()
{
    static const double box[4] = { TRACK_AIM_SHELF_X0, TRACK_AIM_SHELF_X1, TRACK_AIM_SHELF_Y0, TRACK_AIM_SHELF_Y1 };
    return box;
}

/** Shares: is this place in the box, or so many metres beside it */
inline bool trackSeenIn(const double box[4], double x, double y, double beside = 0.0)
{
    const double a = beside / TRACK_AIM_WIDE, b = beside / TRACK_AIM_LONG;
    return x > box[0] - a && x < box[1] + a && y > box[2] - b && y < box[3] + b;
}

/** Shares: a place under the shelf = its nearer side (left, right or the DJ's end; at the back end a pillar stands). The pillar under its end is
 *  itself. False: it was not under it */
inline bool trackSeenOff(double *x, double *y)
{
    const double *box = trackSeenShelf();
    if (trackSeenIn(box, *x, *y) == false || trackSeenIn(trackAimRoom().pillars[0], *x, *y))
        return false;
    const double left = (*x - box[0]) * TRACK_AIM_WIDE, right = (box[1] - *x) * TRACK_AIM_WIDE, front = (*y - box[2]) * TRACK_AIM_LONG;
    if (front < left && front < right)
        *y = box[2] - 0.02 / TRACK_AIM_LONG;
    else if (left < right)
        *x = box[0] - 0.02 / TRACK_AIM_WIDE;
    else
        *x = box[1] + 0.02 / TRACK_AIM_WIDE;
    return true;
}

/** Shares: does the shelf stand between this head and the place? */
inline bool trackSeenShelfStops(int dmx, double x, double y)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr || trackSeenIn(trackAimRoom().pillars[0], x, y))
        return false;                                        // his own aims at that pillar are right
    trackSeenOff(&x, &y);
    const double hx = h->x + h->dx, hy = h->y + h->dy, hit = trackAimHitsBox(trackSeenShelf(), hx, hy, x - hx, y - hy);
    return hit >= 0.0 && hit < 1.0;
}

/** For the drawing: a beam from (hx, hy) shares, `high` metres up, that goes (ux, uy) shares a room width and sinks `sinks` metres a metre (minus: it
 *  rises). How many room widths until it meets the shelf where it hangs; < 0: it goes by, over or under */
inline double trackSeenHangs(double hx, double hy, double high, double ux, double uy, double sinks)
{
    const double *box = trackSeenShelf();
    double in = 0.0, out = 1e6;
    const double p[3] = { hx, hy, high / TRACK_AIM_WIDE }, u[3] = { ux, uy, -sinks };
    const double lo[3] = { box[0], box[2], TRACK_AIM_SHELF_LOW / TRACK_AIM_WIDE }, hi[3] = { box[1], box[3], TRACK_AIM_SHELF_HIGH / TRACK_AIM_WIDE };
    for (int a = 0; a < 3; a++)
    {
        if (std::fabs(u[a]) < 1e-9)
        {
            if (p[a] < lo[a] || p[a] > hi[a])
                return -1.0;
            continue;
        }
        double t0 = (lo[a] - p[a]) / u[a], t1 = (hi[a] - p[a]) / u[a];
        if (t0 > t1) { const double t = t0; t0 = t1; t1 = t; }
        in = t0 > in ? t0 : in;
        out = t1 < out ? t1 : out;
    }
    return in <= out && in > 0.0 ? in : -1.0;
}

/** STRICT: does this head see the place, past the shelf and the four pillars? (a place ON a pillar is seen) `beside`: a beam so wide */
inline bool trackSeen(int dmx, double x, double y, double beside = 0.0)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    x /= TRACK_AIM_WIDE;
    y /= TRACK_AIM_LONG;
    if (beside <= 0.0)
        return trackAimSeesRoom(dmx, x, y) && trackSeenShelfStops(dmx, x, y) == false;
    const double hx = h->x + h->dx, hy = h->y + h->dy, a = beside / TRACK_AIM_WIDE, b = beside / TRACK_AIM_LONG;
    for (int i = 0; i < 5; i++)
    {
        const double *own = i < 4 ? trackAimRoom().pillars[i] : trackSeenShelf();
        const double box[4] = { own[0] - a, own[1] + a, own[2] - b, own[3] + b };
        const double hit = trackAimHitsBox(box, hx, hy, x - hx, y - hy);
        if (hit >= 0.0 && hit < 1.0)
            return false;
    }
    return true;
}

/** Are there people here? The big floor right of the shelf and the front by the DJ, not in a pillar */
inline bool trackSeenFloor(double x, double y)
{
    const bool floor = x >= TRACK_SEEN_LEFT && x <= TRACK_SEEN_RIGHT && y >= TRACK_SEEN_FRONT && y <= TRACK_SEEN_REAR;
    const bool front = x >= TRACK_SEEN_FRONT_LEFT && x <= TRACK_SEEN_RIGHT && y >= TRACK_SEEN_FRONT && y <= TRACK_SEEN_FRONT_REAR;
    if (floor == false && front == false)
        return false;
    for (int i = 0; i < 4; i++)
        if (trackSeenIn(trackAimRoom().pillars[i], x / TRACK_AIM_WIDE, y / TRACK_AIM_LONG, TRACK_SEEN_CLEAR))
            return false;
    return true;
}

/** Is this under the shelf (and not on the pillar at its end)? */
inline bool trackSeenUnder(double x, double y)
{
    x /= TRACK_AIM_WIDE;
    y /= TRACK_AIM_LONG;
    return trackSeenIn(trackSeenShelf(), x, y) && trackSeenIn(trackAimRoom().pillars[0], x, y) == false;
}

/** How many of the seven see it */
inline int trackSeenBy(double x, double y)
{
    int n = 0;
    for (int i = 0; i < 7; i++)
        n += trackSeen(trackAimRoom().heads[i].dmx, x, y) ? 1 : 0;
    return n;
}

/** STRICT, for a head that is to be lit: the place itself where the head sees it, else the nearest one it sees where people are (96, 132: at the front).
 *  True: it is the place itself. (One under the shelf counts as its nearer side first) */
inline bool trackSeenNearest(int dmx, double *x, double *y)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr || std::isfinite(*x) == false || std::isfinite(*y) == false)
        return true;
    double sx = *x / TRACK_AIM_WIDE, sy = *y / TRACK_AIM_LONG;
    const bool under = trackSeenOff(&sx, &sy);
    if (under)
    {
        *x = sx * TRACK_AIM_WIDE;
        *y = sy * TRACK_AIM_LONG;
    }
    if (trackSeen(dmx, *x, *y))
        return under == false;
    const double hx = (h->x + h->dx) * TRACK_AIM_WIDE, hy = (h->y + h->dy) * TRACK_AIM_LONG;
    const auto good = [&](double u, double v) { return trackSeenFloor(u, v) && std::hypot(u - hx, v - hy) >= 0.8 && trackSeen(dmx, u, v, TRACK_SEEN_BEAM); };
    double best = 1e18, bx = *x, by = *y;
    for (double v = TRACK_SEEN_FRONT; v <= TRACK_SEEN_REAR; v += 0.25)
        for (double u = TRACK_SEEN_FRONT_LEFT; u <= TRACK_SEEN_RIGHT; u += 0.25)
        {
            const double d = std::hypot(u - *x, v - *y);
            if (d < best && good(u, v))
            {
                best = d;
                bx = u;
                by = v;
            }
        }
    if (best >= 1e18)
        return under == false;                               // (it sees nothing at all: as it was)
    double part = 0.0;                                       // from the grid's place on towards the wanted one, as far as it still sees
    for (double step = 0.5; step > 0.004; step *= 0.5)
        if (good(bx + (*x - bx) * (part + step), by + (*y - by) * (part + step)))
            part += step;
    *x = bx + (*x - bx) * part;
    *y = by + (*y - by) * part;
    return false;
}

#endif // TRACKSEEN_H
