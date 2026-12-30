/*
  Q Light Controller Plus - TRACK
  trackpillarrun.h

  A build where the light goes round the pillar (TRACK_APP_ROUND_R740).

  Tobias 12-30: "Ligesom vi har disko-kugle build, kan det ogsaa vaere vi skal have et soejle build program, hvor movingheads staar paa soejlen og bygger
  op rundt om soejlen?" and: "Jeg taenkte mere en, hvor hver lampe skiftes til at lyse, saa lyset gaar rundt om soejlen, hurtigere og hurtigere, saadan
  at man fornemmer at det drejer rundt om soejlen en lampe ad gangen, til sidst meget hurtigt." + "Lav evt. begge to paa riggen"

    round      his: all seven stand on the pillar, ONE is lit, and it is the next one round the pillar at every step, a hard change, the same way all the
               build. A step a beat, then two, four, and eight in the last two bars. (The only build where heads are out: his own exception)
    roundsoft  the same way round, but nobody is out: one strong with its neighbours at half, the others at a glow; more and more of them come with it, all
               seven in the last bar. A step a beat, two from half way, four in the last bar

  Both open on the drop's 1 as the climb does (trackshows.h). The order round the pillar is by the heads' bearings from it: 132 23 59 179 1 41 96.
  Here is only how much light each has; when is the engine's (trackpillarrunengine.h). `left` = beats to the drop. Plain C++, no Qt, no state.
*/

#ifndef TRACKPILLARRUN_H
#define TRACKPILLARRUN_H

#include <cmath>

#define TRACK_ROUND_FROM   0.65      // ENERGY: from here (Tobias 12-30: "Disse builds skal foerst komme fra 65% energi")
#define TRACK_ROUND_LEAST  40.0      // ms: no step is shorter (a lamp has to have a whole frame of DMX, or two, at full)
#define TRACK_ROUND_LOW    1.75      // metres up the pillar where they meet as it begins, and as it ends: a little under his own aim (2.3)
#define TRACK_ROUND_HIGH   2.25

struct TrackPillarRun
{
    int beats = 32;                  // of the build, as it began
    int most = 8;                    // steps a beat at the most
    int speed = 0;                   // SPEED: one gear up or down
    int way = 1, first = 0;          // which way round, and who begins
    bool two = false;                // every other head in the look's partner colour
};

/** The heads by their places in the row 132 96 41 23 59 179 1: which one round the pillar */
inline int trackRoundPlace(int i)
{
    static const int place[7] = { 0, 6, 5, 1, 2, 3, 4 };
    return i >= 0 && i < 7 ? place[i] : 0;
}

/** Beats to the drop where the gears change: g = 0 the first one ends, 1 the second, 2 the third. A quarter of the build each, in whole bars */
inline double trackRoundGear(const TrackPillarRun &r, int g)
{
    const int bars = r.beats >= 24 ? 2 : 1;
    return 4.0 * bars * (3 - g);
}

/** Steps a beat with `left` beats to go */
inline double trackRoundPace(const TrackPillarRun &r, bool soft, double left)
{
    double n = 1.0;
    if (soft)
        n = left <= 4.0 ? 4.0 : left <= 2.0 * trackRoundGear(r, 2) ? 2.0 : 1.0;
    else
        n = left <= trackRoundGear(r, 2) ? 8.0 : left <= trackRoundGear(r, 1) ? 4.0 : left <= trackRoundGear(r, 0) ? 2.0 : 1.0;
    n *= r.speed > 0 ? 2.0 : r.speed < 0 ? 0.5 : 1.0;
    return n > r.most ? r.most : n;
}

/** Steps still to go to the drop: whole ones on every beat, so that a change of gear is on a beat too */
inline double trackRoundSteps(const TrackPillarRun &r, bool soft, double left)
{
    double n = 0.0, at = 0.0;
    const double edge[4] = { soft ? 4.0 : trackRoundGear(r, 2), soft ? 2.0 * trackRoundGear(r, 2) : trackRoundGear(r, 1), trackRoundGear(r, 0), 1e9 };
    for (int k = 0; k < 4 && at < left; k++)
    {
        if (edge[k] <= at)
            continue;
        const double to = left < edge[k] ? left : edge[k];
        n += (to - at) * trackRoundPace(r, soft, 0.5 * (at + to));
        at = to;
    }
    return n;
}

/** How much of its light head `i` has */
inline double trackRoundLight(const TrackPillarRun &r, bool soft, int i, double left)
{
    if (left <= 0.0)
        return 1.0;                  // the drop: all seven
    const int now = int(std::floor(1e-6 - trackRoundSteps(r, soft, left))) * r.way + r.first;
    const int d = ((trackRoundPlace(i) - now) % 7 + 7) % 7, off = d > 3 ? 7 - d : d;         // places from the one whose turn it is
    if (soft == false)
        return off == 0 ? 1.0 : 0.0;
    const double gone = left >= r.beats ? 0.0 : 1.0 - left / r.beats, wide = left <= 4.0 ? 4.5 : 2.0 + gone, glow = 0.08 + 0.04 * gone;
    const double lit = off < wide ? std::pow(1.0 - off / wide, 1.3) : 0.0;
    return lit > glow ? lit : glow;
}

/** ... and how high up the pillar they look, metres */
inline double trackRoundHigh(const TrackPillarRun &r, double left)
{
    const double u = left <= 0.0 ? 1.0 : left >= r.beats ? 0.0 : 1.0 - left / r.beats;
    return TRACK_ROUND_LOW + (TRACK_ROUND_HIGH - TRACK_ROUND_LOW) * u;
}

#endif // TRACKPILLARRUN_H
