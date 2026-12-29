/*
  Q Light Controller Plus - TRACK
  trackdrama.h

  The seven moving heads alone (TRACK_APP_DRAMA_R732).

  Tobias 12-28 chose both of these from the ideas he was given: J, the last bar before some big drops where everything dies but the moving
  heads (all seven beams, not one), and C, some breaks with only the moving heads.

    still    the last bar before some of the big drops: every other lamp goes out, and the seven beams stand on ONE place, quite still, as
             narrow as they go, lit without the pump. Then the drop has the whole room. The beams gather in the bar before it, in the
             light the build gives them, so nothing jumps; it takes the place of the build's black last beat. The place is half the times
             the floor before the DJ, 4.9 m from his wall, half the times the pillar under the wine shelf, by his own aims (12-29)
    alone    some breaks have the seven heads and nothing else, in the programmes made for that (one, horizon, ball: trackshows.h). A
             real hit still takes the strobe lamps for its beat, high on the slider, as in every break

  Both are drawn, with dice of their own: whatever else the engine draws stays what it was. When is trackengine.cpp's (r730d...); here are
  only the numbers. Plain C++, no Qt, no state.
*/

#ifndef TRACKDRAMA_H
#define TRACKDRAMA_H

#include <algorithm>

#define TRACK_DRAMA_BAR     4            // still: so many beats of it ...
#define TRACK_DRAMA_GATHER  8            // ... and so many before the drop the beams begin to gather
#define TRACK_DRAMA_THERE   3.4          // ... which take this many to come there, however long their way is
#define TRACK_DRAMA_AHEAD   32           // drawn so long before the drop, or where a shorter build begins
#define TRACK_DRAMA_LEAST   12           // a build with less left is over before it is seen
#define TRACK_DRAMA_SIZE    0.60         // a big drop (dropSizeAt(): four in ten of his builds run into one)
#define TRACK_DRAMA_FROM    0.60         // ENERGY: from where a drop has three or four lamp types to answer with (at 55 % it is the heads and one more)
#define TRACK_DRAMA_REST    (25 * 60 * 1000)         // ms from one to the next: a couple of times an hour at the most, never two builds running
#define TRACK_DRAMA_PLACE   26.0         // where in the programme "one" (its own beat) the seven beams stand: x 6.56 m, y 4.87 m
#define TRACK_DRAMA_BREAK   16           // alone: a shorter break has no time for a programme
#define TRACK_DRAMA_QUIET   0.60         // ... nor one where more than this part is all but silent (the room is dark or a glimmer there, whoever has it),
#define TRACK_DRAMA_KICKS   0.25         // or this part has a kick, or this one a real hit: not for the heads alone. (Of his
#define TRACK_DRAMA_HITS    0.70         // breaks of four bars and more half have a hit on every third beat)

/** still: how many of a hundred big drops, once the rest is over: more the higher the slider */
inline int trackDramaStill(double fader) { return int(30.0 + 25.0 * std::min(1.0, std::max(0.0, (fader - TRACK_DRAMA_FROM) / 0.35))); }

/** ... and how bright the heads stand: they are the only light there is, and the drop has to be more */
inline double trackDramaLevel(double fader) { return 0.45 + 0.40 * std::min(1.0, std::max(0.0, (fader - TRACK_DRAMA_FROM) / 0.40)); }

/** alone: how many of a hundred breaks that can have it. Four in ten of his cannot, and never two running: about one in five of them all */
#define TRACK_DRAMA_ALONE   42

#endif // TRACKDRAMA_H
