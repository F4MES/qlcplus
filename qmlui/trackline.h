/*
  Q Light Controller Plus - TRACK
  trackline.h

  DRAW (TRACK_APP_CONTROL2_R713, Tobias 12-25: "Alt godkendt"): the line his finger drew in the room, made into a way the
  seven moving heads can run. The mockup's figure() with the real heads in it.

    - evenly spaced and a little smoother than a finger; never over the DJ booth (the engine's own figures keep off it too)
    - closed when it comes back to where it began: the heads are spread evenly over it, each begins on its own side, so the ring
      opens, crosses in the middle and opens again. Else they follow each other along it, to and fro
    - a round takes 4, 8 or 16 beats: as long as he drew, never faster than the motors
    - a head whose lamp hangs INSIDE a closed line would have to turn its pan round and round, and it has one and a half turns:
      then all seven run once round and once back, turning on the bar

  Lengths are room widths both ways, as in trackfigures.h (y = the room's y x TRACK_AIM_ASPECT). His stroke comes in as places on the
  map and is brought into the real room once (trackLineMake()); trackLineMap() gives the page its line back. Plain C++, no Qt, no state.
*/

#ifndef TRACKLINE_H
#define TRACKLINE_H

#include "trackfigures.h"
#include "trackshowseen.h"

#define TRACK_LINE_POINTS  96
#define TRACK_LINE_LEAST   (2.1 * TRACK_FIG_METRE)           // shorter than this is no line (the mockup's 0.13 of the depth)
#define TRACK_LINE_FOLLOW  0.045     // on an open line: how far behind each other they run (rounds)
#define TRACK_LINE_TURN    0.15      // once round and back: this share of a round to stop and turn in

struct TrackLine
{
    double x[TRACK_LINE_POINTS], y[TRACK_LINE_POINTS];
    bool closed;                     // the last point goes on to the first
    bool back;                       // ... but once round and once back
    int beats;                       // a round: 4, 8 or 16
    double phase[TRACK_FIG_HEADS];   // each head's place on it, in rounds (TRACK_FIG's own numbers, left to right)
    double from;                     // the round it begins at
    TrackShowSeen seen;              // TRACK_APP_SHELF_R733: the heads that do not see all of it past the wine shelf and the pillars
};

/** Where on the line (0 .. 1, on a closed one it goes round) head `i` is after `round` rounds; i < 0: the first of them */
inline double trackLineOn(const TrackLine &l, double round, int i)
{
    const double p = i < 0 || i >= TRACK_FIG_HEADS ? 0.0 : l.phase[i];
    if (l.closed == false)
        return 0.5 - 0.5 * std::cos(6.283185307179586 * (round + p));
    if (l.back == false)
        return round + p;
    double w = round / 2.0;
    w = 2.0 * (w - std::floor(w));
    const double u = w < 1.0 ? w : w - 1.0, a = TRACK_LINE_TURN;
    const double s = u < a ? u * u / (2.0 * a * (1.0 - a)) : u > 1.0 - a ? 1.0 - (1.0 - u) * (1.0 - u) / (2.0 * a * (1.0 - a))
                                                                        : (u - a / 2.0) / (1.0 - a);
    return (w < 1.0 ? s : 1.0 - s) + p;
}

/** The place in the room for a place on the line */
inline TrackFigPlace trackLineAt(const TrackLine &l, double on)
{
    const int n = TRACK_LINE_POINTS;
    double x;
    if (l.closed)
        x = (on - std::floor(on)) * n;
    else
        x = trackFigBound(0.0, on, 1.0) * (n - 1);
    int i = int(std::floor(x));
    const double t = x - i;
    i = i < 0 ? 0 : i;
    const int a = l.closed ? i % n : (i > n - 1 ? n - 1 : i), b = l.closed ? (i + 1) % n : (i + 1 > n - 1 ? n - 1 : i + 1);
    return TrackFigPlace{ l.x[a] + (l.x[b] - l.x[a]) * t, l.y[a] + (l.y[b] - l.y[a]) * t };
}

/** TRACK_APP_SHELF_R733: where head `i` looks after `round` rounds: on the line, and where it does not see that, beside it where it does */
inline TrackFigPlace trackLineGoes(const TrackLine &l, double round, int i)
{
    TrackFigPlace p = trackLineAt(l, trackLineOn(l, round, i));
    if (i < 0 || i >= TRACK_FIG_HEADS || l.seen.on[i] == false)
        return p;
    double x = p.x * TRACK_AIM_WIDE, y = p.y * TRACK_AIM_WIDE;
    const double u = round / l.seen.round;
    trackShowSeenMove(l.seen, i, TRACK_SEEN_STEPS * (u - std::floor(u)), 1.0, &x, &y);
    return TrackFigPlace{ x / TRACK_AIM_WIDE, y / TRACK_AIM_WIDE };
}

/** Point i of the line on the map: what the page draws */
inline void trackLineMap(const TrackLine &l, int i, double *x, double *y)
{
    *x = l.x[i];
    *y = l.y[i] / TRACK_AIM_ASPECT;
    trackAimOut(x, y);
}

/** The bearing from a lamp to the line at `on`, going on from `was` (degrees, never a jump) */
inline double trackLineBearing(const TrackAimHead &h, const TrackLine &l, double on, double was, bool first)
{
    const TrackFigPlace p = trackLineAt(l, on);
    const double b = trackAimDeg(std::atan2(p.y - (h.y + h.dy) * TRACK_AIM_ASPECT, p.x - h.x - h.dx));
    return first ? b : was + trackAimWrap(b - was);
}

/** The way a head turns for this line: of the pans (and the tilt over the top) that reach it now, the nearest that has room for
 *  the whole of it before the end stops */
inline bool trackLineSide(const TrackLine &l, int i, int dmx, double round, double panNow, double tiltNow, int *pan16, int *tilt16)
{
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return false;
    // the whole of what it will turn through, from where it begins
    const double at = trackLineOn(l, round, i), p = i < 0 ? 0.0 : l.phase[i];
    const double from = l.closed ? (l.back ? p : at) : 0.0;
    double b = trackLineBearing(*h, l, at, 0.0, true);
    double here = b, lo = b, hi = b;
    for (int dir = -1; dir <= 1; dir += 2)
    {
        b = here;
        const double end = l.closed && l.back == false ? at + dir : dir < 0 ? from : from + 1.0;
        const int n = 144;
        for (int k = 1; k <= n; k++)
        {
            b = trackLineBearing(*h, l, at + (end - at) * k / n, b, false);
            lo = b < lo ? b : lo;
            hi = b > hi ? b : hi;
        }
    }
    if (i >= 0 && i < TRACK_FIG_HEADS && l.seen.on[i])       // TRACK_APP_SHELF_R733: its own way, once round
        for (int k = 0; k <= 144; k++)
        {
            const TrackFigPlace q = trackLineGoes(l, round + l.seen.round * k / 144.0, i);
            const double g = trackAimDeg(std::atan2(q.y - (h->y + h->dy) * TRACK_AIM_ASPECT, q.x - h->x - h->dx));
            b = k == 0 ? g : b + trackAimWrap(g - b);
            lo = k == 0 || b < lo ? b : lo;
            hi = k == 0 || b > hi ? b : hi;
            here = k == 0 ? b : here;
        }
    const TrackFigPlace now = trackLineGoes(l, round, i);
    const double way = std::hypot(now.x - h->x - h->dx, now.y - (h->y + h->dy) * TRACK_AIM_ASPECT);
    const double range = trackAimRange(*h), pNow = panNow / 65536.0 * TRACK_AIM_PAN, tNow = (tiltNow / 256.0 - 128.0) * range / 256.0;
    const double off = trackAimDeg(std::atan(way / trackAimDeep(*h))), turn = h->turn + h->dTurn;
    double best = 1e18;
    for (int side = 1; side >= -1; side -= 2)
    {
        for (int k = -4; k <= 5; k++)
        {
            const double shift = -turn + (side < 0 ? 180.0 : 0.0) + 360.0 * k, pan = here + shift;
            if (pan < TRACK_AIM_STOP || pan > TRACK_AIM_PAN - TRACK_AIM_STOP)
                continue;
            const double under = TRACK_AIM_STOP + 5.0 - (lo + shift), over = hi + shift - (TRACK_AIM_PAN - TRACK_AIM_STOP - 5.0);
            const double tilt = side * off + h->lean + h->dLean;
            const double dp = std::fabs(pan - pNow), dt = std::fabs(tilt - tNow);
            double cost = dp > dt ? dp + 0.2 * dt : dt + 0.2 * dp;
            cost += 1000.0 * ((under > 0.0 ? under : 0.0) + (over > 0.0 ? over : 0.0));      // no room for all of it: the least short
            if (cost < best)
            {
                best = cost;
                *pan16 = int(std::lround(pan / TRACK_AIM_PAN * 65536.0));
                *tilt16 = int(std::lround(trackFigBound(0.0, (tilt * 256.0 / range + 128.0) * 256.0, 65535.0)));
            }
        }
    }
    return best < 1e18;
}

/** How fast the motors must go for it, of what they can (1 = just), for a round of `seconds`. The part of a line that goes
 *  right under a lamp does not count: there the pan stays behind for a moment, whatever the speed */
inline double trackLineSpeed(const TrackLine &l, const int *heads, double seconds)
{
    double worst = 0.0;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        if (heads[i] <= 0)
            continue;
        int pan = 0, tilt = 0, count = 0;
        const int n = 240;
        const double rounds = l.back ? 2.0 : 1.0;
        if (trackLineSide(l, i, heads[i], 0.0, 32768.0, 32768.0, &pan, &tilt) == false)
            continue;
        trackFigTo(heads[i], trackLineGoes(l, 0.0, i), &pan, &tilt, pan, tilt);
        double v[240];
        for (int k = 1; k <= n; k++)
        {
            const int p0 = pan, t0 = tilt;
            trackFigTo(heads[i], trackLineGoes(l, rounds * k / n, i), &pan, &tilt, p0, t0);
            const double dt = seconds * rounds / n;
            const double a = std::fabs(double(pan - p0)) / 256.0 / dt / TRACK_FIG_PAN, b = std::fabs(double(tilt - t0)) / 256.0 / dt / TRACK_FIG_TILT;
            v[count++] = a > b ? a : b;
        }
        // (the fastest eighth is let off: a head that is behind there cuts the corner and has the line again at once)
        double lo = 0.0, hi = 50.0;
        for (int k = 0; k < 24; k++)
        {
            const double mid = (lo + hi) / 2.0;
            int over = 0;
            for (int c = 0; c < count; c++)
                over += v[c] > mid ? 1 : 0;
            (over > count / 8 ? lo : hi) = mid;
        }
        worst = hi > worst ? hi : worst;
    }
    return worst;
}

/** His stroke (count places on the map, x0, y0, x1, y1 ..., 0..1), drawn in `drawn` beats of `beatMs`, as a line for these heads
 *  (their DMX addresses by TRACK_FIG's numbers, 0 = not there). False: too short, it was no line */
inline bool trackLineMake(TrackLine *l, const double *xy, int count, double drawn, double beatMs, const int *heads)
{
    const int most = 512, n = TRACK_LINE_POINTS;
    static double px[513], py[513], at[513];                 // (the GUI's thread only)
    int m = 0;
    for (int k = 0; k < count && m < most; k++)
    {
        if (std::isfinite(xy[2 * k]) == false || std::isfinite(xy[2 * k + 1]) == false)
            continue;
        double mx = xy[2 * k], my = xy[2 * k + 1];
        trackAimIn(&mx, &my);
        const double x = trackFigBound(TRACK_FIG_WALL, mx, 1.0 - TRACK_FIG_WALL);
        const double y = trackFigBound(TRACK_FIG_BOOTH, my * TRACK_AIM_ASPECT, TRACK_AIM_ASPECT - TRACK_FIG_WALL);
        if (m > 0 && x == px[m - 1] && y == py[m - 1])
            continue;
        px[m] = x;
        py[m] = y;
        m++;
    }
    if (m < 2)
        return false;
    double len = 0.0, x0 = px[0], x1 = px[0], y0 = py[0], y1 = py[0];
    at[0] = 0.0;
    for (int k = 1; k < m; k++)
    {
        len += std::hypot(px[k] - px[k - 1], py[k] - py[k - 1]);
        at[k] = len;
        x0 = std::fmin(x0, px[k]); x1 = std::fmax(x1, px[k]);
        y0 = std::fmin(y0, py[k]); y1 = std::fmax(y1, py[k]);
    }
    if (len < TRACK_LINE_LEAST)
        return false;
    const double box = std::hypot(x1 - x0, y1 - y0), gap = std::hypot(px[m - 1] - px[0], py[m - 1] - py[0]);
    l->closed = len > 1.7 * box && gap < 0.38 * box;
    if (l->closed)
    {
        len += gap;
        px[m] = px[0];
        py[m] = py[0];
        at[m] = len;
        m++;
    }
    // evenly spaced, and three times a little smoother
    double x[TRACK_LINE_POINTS], y[TRACK_LINE_POINTS];
    int j = 0;
    for (int i = 0; i < n; i++)
    {
        const double d = len * i / (l->closed ? n : n - 1);
        while (j < m - 2 && at[j + 1] < d)
            j++;
        const double way = at[j + 1] - at[j], u = way > 0.0 ? trackFigBound(0.0, (d - at[j]) / way, 1.0) : 0.0;
        x[i] = px[j] + (px[j + 1] - px[j]) * u;
        y[i] = py[j] + (py[j + 1] - py[j]) * u;
    }
    for (int r = 0; r < 3; r++)
    {
        for (int i = 0; i < n; i++)
        {
            const int a = l->closed ? (i + n - 1) % n : (i > 0 ? i - 1 : 0), b = l->closed ? (i + 1) % n : (i < n - 1 ? i + 1 : n - 1);
            l->x[i] = (x[a] + 2.0 * x[i] + x[b]) / 4.0;
            l->y[i] = (y[a] + 2.0 * y[i] + y[b]) / 4.0;
        }
        for (int i = 0; i < n; i++)
        {
            x[i] = l->x[i];
            y[i] = l->y[i];
        }
    }
    // does a lamp hang inside it?
    l->back = false;
    double cx = 0.0, cy = 0.0;
    for (int i = 0; i < n; i++)
    {
        cx += l->x[i] / n;
        cy += l->y[i] / n;
    }
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        l->phase[i] = 0.0;
        const TrackAimHead *h = heads[i] > 0 && l->closed ? trackAimHead(heads[i]) : nullptr;
        if (h == nullptr)
            continue;
        double b = trackLineBearing(*h, *l, 0.0, 0.0, true);
        const double first = b;
        for (int k = 1; k <= 2 * n; k++)
            b = trackLineBearing(*h, *l, double(k) / (2 * n), b, false);
        if (std::fabs(b - first) > 180.0)
            l->back = true;
    }
    // who runs where
    double key[TRACK_FIG_HEADS];
    int order[TRACK_FIG_HEADS], have = 0;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        const TrackAimHead *h = heads[i] > 0 ? trackAimHead(heads[i]) : nullptr;
        key[i] = 0.0;
        if (h == nullptr)
            continue;
        const double hx = h->x, hy = h->y * TRACK_AIM_ASPECT;
        if (l->closed)
        {
            // its own side: the point of the line in the lamp's direction, seen from the middle
            double least = 1e9;
            const double own = std::atan2(hy - cy, hx - cx);
            for (int k = 0; k < n; k++)
            {
                const double d = std::fabs(trackAimWrap(trackAimDeg(std::atan2(l->y[k] - cy, l->x[k] - cx) - own)));
                if (d < least)
                {
                    least = d;
                    key[i] = double(k) / n;
                }
            }
        }
        else
            key[i] = hx * (l->x[n - 1] - l->x[0]) + hy * (l->y[n - 1] - l->y[0]);
        int k = have++;
        while (k > 0 && key[order[k - 1]] > key[i])
        {
            order[k] = order[k - 1];
            k--;
        }
        order[k] = i;
    }
    if (l->closed)
    {
        // evenly spread, and all of them turned so that each is as close to its own side as can be
        double mean = 0.0;
        for (int k = 0; k < have; k++)
        {
            const double d = key[order[k]] - double(k) / have + 0.5;
            mean += (d - std::floor(d) - 0.5) / have;
        }
        for (int k = 0; k < have; k++)
            l->phase[order[k]] = double(k) / have + mean;
        l->from = 0.0;
    }
    else
    {
        for (int k = 0; k < have; k++)
            l->phase[order[k]] = (k - have + 1) * TRACK_LINE_FOLLOW;
        l->from = 0.5;                                       // his finger is at its end
    }
    // TRACK_APP_SHELF_R733: who does not see all of it
    l->seen = TrackShowSeen();
    TrackShowSeen seen;
    seen.round = l->back ? 2.0 : 1.0;
    for (int i = 0; i < TRACK_FIG_HEADS; i++)
    {
        if (heads[i] <= 0)
            continue;
        const auto place = [&](int f, double *mx, double *my) {
            const TrackFigPlace p = trackLineAt(*l, trackLineOn(*l, seen.round * f / TRACK_SEEN_STEPS, i));
            *mx = p.x * TRACK_AIM_WIDE;
            *my = p.y * TRACK_AIM_WIDE;
        };
        for (int f = 0; f < TRACK_SEEN_STEPS && seen.on[i] == false; f++)
        {
            double mx = 0.0, my = 0.0;
            place(f, &mx, &my);
            seen.on[i] = trackSeen(heads[i], mx, my) == false || trackSeenUnder(mx, my);
        }
        if (seen.on[i])
            trackShowSeenWay(heads[i], true, place, &seen.way[i][TRACK_SEEN_WAYS - 1]);
    }
    l->seen = seen;
    // as long as he drew, and no faster than the motors
    l->beats = drawn < 1.7 ? 4 : drawn < 5.0 ? 8 : 16;
    while (l->beats < 16 && trackLineSpeed(*l, heads, l->beats * beatMs / 1000.0) > 1.0)
        l->beats *= 2;
    return true;
}

#endif // TRACKLINE_H
