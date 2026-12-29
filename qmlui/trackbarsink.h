// trackbarsink.h: TRACK_APP_BARS_R731 (Tobias 12-28, "taget falder i buildet"): the laser roof through a build. It goes up in a dark
// beat, sinks slowly towards home while the build climbs, and is up again in the dark beat before the drop (at the slider's stop on the drop, lit). The ways only: how high (0 home, 1 the top) at which beat. No Qt
// here and no state, so they can be tried on their own.
#ifndef TRACKBARSINK_H
#define TRACKBARSINK_H

#include <cmath>

struct TrackBarSink
{
    static double clamp(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

    // at: beats since it began; whole: the beats it has to the drop. Up in the first beat, the bars dark; then down, soft at both ends, home a beat
    // before the drop: in that one it goes up again
    static double roof(double at, double whole)
    {
        const double u = clamp((at - 1.0) / (whole - 2.0 < 1.0 ? 1.0 : whole - 2.0));
        return 1.0 - (0.6 * u + 0.4 * u * u * (3.0 - 2.0 * u));
    }

    // at: beats since the drop; from: where the roof was. Up as fast as the mirrors go (a fifth of a second), a bar at the top, and home
    static double shoot(double at, double beatMs, double from, double fall)
    {
        const double u = clamp(at * beatMs / 200.0), left = 1.0 - u;
        const double up = from + (1.0 - from) * (1.0 - left * left * left);
        return at < 4.0 ? up : 0.5 + 0.5 * std::cos(3.141592653589793 * clamp((at - 4.0) / fall));
    }
    static double shootFall(bool stop) { return stop ? 3.5 : 28.0; }      // slow and soft; at the slider's stop as quick as it went up
};

#endif
