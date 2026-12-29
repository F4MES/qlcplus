/*
  Q Light Controller Plus - TRACK
  trackshowseen.h

  A picture of trackshows.h past the wine shelf and the pillars (TRACK_APP_SHELF_R733): where a head's place is hidden from it, it goes a way of its own
  beside the picture's, in time with the others and lit: at every moment the nearest place it sees where people are, and from one to the next no
  faster than need be. The way is worked out once a picture (a few ms), at three sizes of it (`way`: ENERGY); where the head sees its own place it has
  just that, to the hair.

  Plain C++, no Qt.
*/

#ifndef TRACKSHOWSEEN_H
#define TRACKSHOWSEEN_H

#include <algorithm>
#include <cmath>
#include <vector>

#include "trackseen.h"

#define TRACK_SEEN_STEPS   48        // moments of a round
#define TRACK_SEEN_WAYS    3         // the picture's `way`: 0.55, 0.775, 1
#define TRACK_SEEN_GRID    0.40      // metres between the places that are tried
#define TRACK_SEEN_REACH   1.05      // metres from one moment to the next, at the most
#define TRACK_SEEN_CALM    8.0       // how much a step counts against a place further off

struct TrackShowSeen
{
    struct Spot { float x, y, own; };            // own 1: the picture's place, 0: this one
    bool on[7] = { };                            // this head has a way of its own
    bool still[7] = { };                         // the flower, the climb: its petal is this one
    double petal[7][2] = { };
    std::vector<Spot> way[7][TRACK_SEEN_WAYS];   // STEPS + 1 of them; the hop: its eight places
    double round = 32.0;                         // beats of the whole of it
};

/** One head's way round: `at(f)` its place in the picture at moment f (0 .. STEPS), metres. `turns`: the last moment is the first again */
template <typename At> inline void trackShowSeenWay(int dmx, bool turns, At at, std::vector<TrackShowSeen::Spot> *out)
{
    struct P { double x, y; };
    const int N = TRACK_SEEN_STEPS;
    const TrackAimHead *h = trackAimHead(dmx);
    out->clear();
    if (h == nullptr)
        return;
    std::vector<P> want;
    std::vector<char> sees;
    for (int f = 0; f <= N; f++)
    {
        P p = { 0.0, 0.0 };
        at(f, &p.x, &p.y);
        want.push_back(p);
        sees.push_back(trackSeen(dmx, p.x, p.y) && trackSeenUnder(p.x, p.y) == false ? 1 : 0);
    }
    const double hx = (h->x + h->dx) * TRACK_AIM_WIDE, hy = (h->y + h->dy) * TRACK_AIM_LONG;
    const auto good = [&](double x, double y) { return trackSeenFloor(x, y) && std::hypot(x - hx, y - hy) >= 0.8 && trackSeen(dmx, x, y, TRACK_SEEN_BEAM); };
    // the places it could have, and who of them are neighbours
    const int W = int((TRACK_SEEN_RIGHT - TRACK_SEEN_FRONT_LEFT) / TRACK_SEEN_GRID) + 1, L = int((TRACK_SEEN_REAR - TRACK_SEEN_FRONT) / TRACK_SEEN_GRID) + 1;
    std::vector<P> free;
    std::vector<int> index(size_t(W * L), -1);
    for (int j = 0; j < L; j++)
        for (int i = 0; i < W; i++)
        {
            const P p = { TRACK_SEEN_FRONT_LEFT + i * TRACK_SEEN_GRID, TRACK_SEEN_FRONT + j * TRACK_SEEN_GRID };
            if (good(p.x, p.y))
            {
                index[size_t(j * W + i)] = int(free.size());
                free.push_back(p);
            }
        }
    const int n = int(free.size());
    if (n == 0)
        return;
    const int R = int(TRACK_SEEN_REACH / TRACK_SEEN_GRID);
    std::vector<std::vector<int> > beside{ size_t(n) };
    for (int j = 0; j < L; j++)
        for (int i = 0; i < W; i++)
        {
            const int a = index[size_t(j * W + i)];
            for (int v = -R; a >= 0 && v <= R; v++)
                for (int u = -R; u <= R; u++)
                {
                    const int x = i + u, y = j + v;
                    const int b = x >= 0 && x < W && y >= 0 && y < L ? index[size_t(y * W + x)] : -1;
                    if (b >= 0 && std::hypot(u, v) * TRACK_SEEN_GRID <= TRACK_SEEN_REACH)
                        beside[size_t(a)].push_back(b);
                }
        }
    // the cheapest way through the moments, twice round so that it closes; place n is its own in the picture
    const int laps = turns ? 3 : 1, all = laps * N + 1;
    std::vector<double> cost(size_t(n + 1), 0.0), then(size_t(n + 1), 0.0);
    std::vector<std::vector<short> > from{ size_t(all) };
    const auto far2 = [](const P &a, const P &b) { const double x = a.x - b.x, y = a.y - b.y; return x * x + y * y; };
    for (int k = 0; k < all; k++)
    {
        const int f = turns ? k % N : k, g = k > 0 ? (turns ? (k - 1) % N : k - 1) : 0;
        const P &w = want[size_t(f)], &v = want[size_t(g)];
        std::vector<short> &come = from[size_t(k)];
        come.assign(size_t(n + 1), -1);
        for (int a = 0; a <= n; a++)
        {
            if (a == n && sees[size_t(f)] == 0)
            {
                then[size_t(a)] = 1e15;
                continue;
            }
            const P &p = a < n ? free[size_t(a)] : w;
            const double here = a < n ? far2(p, w) + 0.02 : 0.0;
            if (k == 0)
            {
                then[size_t(a)] = here;
                continue;
            }
            double best = 1e15;
            int who = -1;
            const auto step = [&](int b, const P &q) {
                const double c = cost[size_t(b)] + TRACK_SEEN_CALM * far2(p, q);
                if (c < best)
                {
                    best = c;
                    who = b;
                }
            };
            if (a < n)
            {
                for (int b : beside[size_t(a)])
                    step(b, free[size_t(b)]);
                if (cost[size_t(n)] < 1e14)
                    step(n, v);
            }
            else
                for (int b = 0; b <= n; b++)
                {
                    const P &q = b < n ? free[size_t(b)] : v;
                    if (cost[size_t(b)] < 1e14 && (b == n || far2(p, q) <= 2.0 * TRACK_SEEN_REACH * TRACK_SEEN_REACH))
                        step(b, q);
                }
            if (who < 0)                                     // (nothing near enough: from the cheapest there is)
                for (int b = 0; b < n; b++)
                    step(b, free[size_t(b)]);
            then[size_t(a)] = best + here;
            come[size_t(a)] = short(who);
        }
        cost.swap(then);
    }
    int a = int(std::min_element(cost.begin(), cost.end()) - cost.begin());
    std::vector<int> took(size_t(all), a);
    for (int k = all - 1; k > 0; k--)
        took[size_t(k - 1)] = a = std::max(0, int(from[size_t(k)][size_t(a)]));
    const int first = turns ? N : 0;                         // (the lap in the middle)
    std::vector<P> way;
    std::vector<char> own;
    for (int f = 0; f <= N; f++)
    {
        const int b = took[size_t(first + (turns ? f % N : f))];
        own.push_back(b == n ? 1 : 0);
        way.push_back(b == n ? want[size_t(f)] : free[size_t(b)]);
    }
    // the grid's corners off it, as long as the head still sees it
    for (int pass = 0; pass < 12; pass++)
        for (int f = 0; f <= N; f++)
        {
            if (own[size_t(f)] != 0 || (turns == false && (f == 0 || f == N)))
                continue;
            const P &l = way[size_t(f > 0 ? f - 1 : N - 1)], &r = way[size_t(f < N ? f + 1 : 1)];
            const P q = { 0.5 * way[size_t(f)].x + 0.25 * (l.x + r.x), 0.5 * way[size_t(f)].y + 0.25 * (l.y + r.y) };
            if (good(q.x, q.y))
                way[size_t(f)] = q;
        }
    if (turns)
        way[size_t(N)] = way[0];
    for (int f = 0; f <= N; f++)
        out->push_back(TrackShowSeen::Spot{ float(way[size_t(f)].x), float(way[size_t(f)].y), float(own[size_t(f)]) });
}

/** The place it goes to instead of (x, y) in moment `f` (0 .. STEPS) with the picture at this `way` */
inline void trackShowSeenMove(const TrackShowSeen &s, int i, double f, double way, double *x, double *y)
{
    const double w = std::min(std::max((way - 0.55) / 0.225, 0.0), 1.9999), wide = 1.0 - (w - std::floor(w));
    double sum[2] = { 0.0, 0.0 };
    for (int k = 0; k < 2; k++)
    {
        const std::vector<TrackShowSeen::Spot> &p = s.way[i][int(w) + k];
        double at[2] = { *x, *y };
        if (p.size() == size_t(TRACK_SEEN_STEPS + 1))        // (at this size it sees all of it: empty)
        {
            const double g = std::min(std::max(f, 0.0), TRACK_SEEN_STEPS - 1e-6), u = g - std::floor(g);
            const TrackShowSeen::Spot &a = p[size_t(g)], &b = p[size_t(g) + 1];
            at[0] = (1.0 - u) * (a.own > 0.5f ? *x : a.x) + u * (b.own > 0.5f ? *x : b.x);
            at[1] = (1.0 - u) * (a.own > 0.5f ? *y : a.y) + u * (b.own > 0.5f ? *y : b.y);
        }
        sum[0] += (k == 0 ? wide : 1.0 - wide) * at[0];
        sum[1] += (k == 0 ? wide : 1.0 - wide) * at[1];
    }
    *x = sum[0];
    *y = sum[1];
}

#endif // TRACKSHOWSEEN_H
