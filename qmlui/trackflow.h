/*
  Q Light Controller Plus - TRACK
  trackflow.h

  From look to look (TRACK_APP_FLOW_R736; Tobias 12-30: "Kan vi lave mere flydende overgange mellem 'looks'? Synes det ser maerkeligt ud naar den skifter
  f.eks. til kickchase", "dem hvor de gaar 1 lampe ad gangen passer bedre midt i en sektion. De hurtige kick-chases ... er bedst efter et hul, eller lige paa
  droppet").

    a fast kick-chase (the light through the whole row within a kick, on the laser bars or the strobe lamps) begins on a drop's 1 or on the kick that comes
    back after a hole, never at a plain turn. It has the row for 4 to 16 bars, to where the music turns
    in the middle of a section the chases go one lamp at a time
    a chase that comes or goes there does it as a whole row, over 1 to 2 bars: the old look goes down as the new one comes up (tracksmooth.h)
    one thing at a time: the look, two bars later the colour, four bars later the heads' own programme

  Only the numbers are here; when, is trackflowengine.h's. Plain C++, no Qt, no state.
*/

#ifndef TRACKFLOW_H
#define TRACKFLOW_H

#include <algorithm>
#include <cmath>

#define TRACK_FLOW_FROM     0.595     // ENERGY: a fast kick-chase from here
#define TRACK_FLOW_LAMPS    0.645     // ... on the strobe lamps from here (TRACK_APP_STROBES_R738; Tobias 12-30: "fra 65 %")
#define TRACK_FLOW_COLOUR   8         // beats after the look: the room's colour ...
#define TRACK_FLOW_HEADS    16        // ... and the heads' own programme, where the next turn is as far again

struct TrackFlow
{
    static double line(double at, double from, double to) { return std::min(1.0, std::max(0.0, (at - from) / (to - from))); }

    /** How many of a hundred drops begin with one, and how many of the kicks that come back */
    static double onDrop(double energy) { return 0.25 + 0.45 * line(energy, 0.60, 0.75) + 0.20 * line(energy, 0.75, 0.90); }
    static double onHole(double energy, bool drop) { return (drop ? 0.70 : 0.40) + 0.15 * line(energy, 0.60, 0.90); }

    /** Beats it lasts at least, before a turn of the music may end it */
    static int least(double energy) { return energy < 0.745 ? 16 : energy < 0.945 ? 32 : 44; }

    /** Beats an old look and a new one take over each other: whole and even, so that what has no half way turns on a beat */
    static int beats(double energy, double times)
    {
        const double b = energy < 0.45 ? 8.0 : energy < 0.945 ? 6.0 : 4.0;
        return std::min(16, std::max(2, 2 * int(b * times / 2.0 + 0.5)));
    }
};

#endif // TRACKFLOW_H
