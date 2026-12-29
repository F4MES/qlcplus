/*
  Q Light Controller Plus - TRACK
  trackwake.h

  The snake wakes the lamps (TRACK_APP_WAKE_R731).

  Tobias 12-28, of the ideas for the light: U, "the strobe lamps lighting up as the heads' snake passes them". The seven spots of the snake
  (trackshows.h) wind through the room, and where the first of them goes by a strobe lamp, that lamp glows up softly and falls again behind it: the
  snake draws its light after it along the walls. Between two visits a lamp stands at about 1 %. Never all of them: the snake is one place in the room.

  Here is only WHEN the snake's head goes by a lamp, and how much of its light the lamp has around then: beats of the picture's own round of 32.
  When it plays, how bright and in which colour is the engine's (r730Wake... in trackengine.cpp).

  Metres as in trackshows.h. Plain C++, no Qt.
*/

#ifndef TRACKWAKE_H
#define TRACKWAKE_H

#include <algorithm>
#include <cmath>
#include <vector>

#include "trackshows.h"

#define TRACK_WAKE_REACH  4.4        // metres: a lamp further than this from the snake's way sleeps on
#define TRACK_WAKE_CLOSE  2.0        // ... and one so near it has all its light
#define TRACK_WAKE_LEAST  0.55       // what the furthest has of it
#define TRACK_WAKE_UP     1.6        // beats of the picture that a lamp comes up in before the snake's head is there ...
#define TRACK_WAKE_DOWN   4.4        // ... and goes down in behind it
#define TRACK_WAKE_APART  1.7        // two lamps are never woken closer than this
#define TRACK_WAKE_FLOOR  0.01

/** The snake's round, as the lamps see it: (x, y) of each lamp, metres. In the order the head comes by; a lamp in the bend of its way may come twice */
inline std::vector<TrackWakePass> trackWakeRound(int spot, double way, const std::vector<std::pair<double, double> > &lamps)
{
    const int n = 320;
    TrackShow s;                     // (the first head here has the snake's first place)
    s.id = TrackShow::Snake;
    s.spot = spot;
    s.way = way;
    std::vector<TrackWakePass> out;
    for (size_t l = 0; l < lamps.size(); l++)
    {
        std::vector<double> d(static_cast<size_t>(n));
        double least = 1e9;
        for (int f = 0; f < n; f++)
        {
            const TrackShowPlace p = trackShowAt(s, 0, 32.0 * f / n);
            d[size_t(f)] = std::hypot(p.x - lamps[l].first, p.y - lamps[l].second);
            least = std::fmin(least, d[size_t(f)]);
        }
        for (int f = 0; f < n; f++)
        {
            const double here = d[size_t(f)], before = d[size_t((f + n - 1) % n)], after = d[size_t((f + 1) % n)];
            if (here < before && here <= after && here <= TRACK_WAKE_REACH && here < least + 0.6)
            {
                const double u = trackFigBound(0.0, (here - TRACK_WAKE_CLOSE) / (TRACK_WAKE_REACH - TRACK_WAKE_CLOSE), 1.0);
                out.push_back(TrackWakePass{ int(l), 32.0 * f / n, 1.0 - (1.0 - TRACK_WAKE_LEAST) * u });
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const TrackWakePass &a, const TrackWakePass &b) { return a.at < b.at; });
    // the lamps in a corner lie at the same bend of its way: one after another there too, along the walls (their row is their x), to where it goes
    for (size_t from = 0; from < out.size();)
    {
        size_t to = from + 1;
        while (to < out.size() && out[to].at - out[to - 1].at < TRACK_WAKE_APART)
            to++;
        const bool right = lamps[size_t(out[to - 1].lamp)].first >= lamps[size_t(out[from].lamp)].first;
        std::vector<TrackWakePass> run(out.begin() + long(from), out.begin() + long(to));
        std::sort(run.begin(), run.end(), [&](const TrackWakePass &a, const TrackWakePass &b) {
            return right ? lamps[size_t(a.lamp)].first < lamps[size_t(b.lamp)].first : lamps[size_t(a.lamp)].first > lamps[size_t(b.lamp)].first; });
        for (size_t k = from; k < to; k++)
        {
            const double at = out[k].at;
            out[k] = run[k - from];
            out[k].at = at;
        }
        from = to;
    }
    for (size_t k = 1; k < out.size(); k++)
        out[k].at = std::fmax(out[k].at, out[k - 1].at + TRACK_WAKE_APART);
    return out;
}

/** How much of its light a lamp has at the picture's beat `page` (any number of rounds in) */
inline double trackWakeAt(const std::vector<TrackWakePass> &round, int lamp, double page)
{
    double most = 0.0;
    for (const TrackWakePass &p : round)
    {
        if (p.lamp != lamp)
            continue;
        const double u = page - p.at - 32.0 * std::floor((page - p.at + TRACK_WAKE_UP) / 32.0);      // from -UP on
        const double g = u < 0.0 ? trackFigSmooth(1.0 + u / TRACK_WAKE_UP) : trackFigSmooth(1.0 - trackFigBound(0.0, u / TRACK_WAKE_DOWN, 1.0));
        most = std::fmax(most, g * p.part);
    }
    return TRACK_WAKE_FLOOR + (1.0 - TRACK_WAKE_FLOOR) * most;
}

#endif // TRACKWAKE_H
