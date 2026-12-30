/*
  Q Light Controller Plus - TRACK
  trackbreath.h

  The strobe lamps in a break (TRACK_APP_STROBES_R738; Tobias 12-30: "vi skal have lavet en ny til breaks hvor de langsomt "aander" paa tilfaeldige lamper").

  One lamp swells softly from nothing over a bar and falls over the next two. The next one begins on the bar line where it is half way down, on the other side of
  the room if it can: the light wanders, there is always one or two of them, and never a dark gap in the middle. Only the numbers are here; when, is
  trackbreathengine.h's. Plain C++, no Qt, no state.
*/

#ifndef TRACKBREATH_H
#define TRACKBREATH_H

#include <algorithm>
#include <cmath>

#define TRACK_BREATH_FROM   0.40       // ENERGY: from here, where the engine has the strobe lamps in a break
#define TRACK_BREATH_THREE  0.80       // a third lamp now and then from here

struct TrackBreath
{
    static double line(double at, double from, double to) { return std::min(1.0, std::max(0.0, (at - from) / (to - from))); }

    /** 0 .. 1 with no corner in it at either end */
    static double soft(double x) { return 0.5 - 0.5 * std::cos(3.14159265358979 * std::min(1.0, std::max(0.0, x))); }

    /** The light of a lamp `t` beats into its breath */
    static double light(double t, double rise, double fall)
    {
        return t <= 0.0 || t >= rise + fall ? 0.0 : t < rise ? soft(t / rise) : soft((rise + fall - t) / fall);
    }

    /** The top of it, of what his faders give */
    static double top(double energy) { return 0.18 + 0.14 * line(energy, 0.40, 0.90); }

    /** A slow song (under 100 bpm), or one in half time: half as long, or it stands still */
    static bool quick(double beatMs, bool half) { return beatMs > 600.0 || half; }

    /** How many of a hundred bars between two breaths have one of their own */
    static int third(double energy) { return int(50.0 * line(energy, TRACK_BREATH_THREE, 1.0) + 0.5); }

    /** Up to half a beat before `end` it is gone, softly, over a beat and a half */
    static double before(double beats) { return soft((beats - 0.5) / 1.5); }
};

#endif // TRACKBREATH_H
