/*
  Q Light Controller Plus
  tracklift.h

  TRACK_APP_LIFT_R739 (Tobias 12-30, to "builds that start full: the bars are lit from the first bars and nothing is left to grow":
  "Taenker A ret"). The laser bars in a build that runs into a drop: out for the first half of it, then they count up from the DJ, one
  more at a time and never one less, weak at the first and stronger with each. The drop is the most.

  Plain C++17, no Qt.
*/

#ifndef TRACKLIFT_H
#define TRACKLIFT_H

#define TRACK_LIFT_FROM    0.345      // ENERGY: from here
#define TRACK_LIFT_LEAST   16         // beats a build has at least
#define TRACK_LIFT_WEAK    0.32       // the first bar's light ...
#define TRACK_LIFT_FULL    1.00       // ... and all six on the last beat
#define TRACK_LIFT_GIVES   1.35       // the heads' light while the bars are out, where nobody else carries the build

struct TrackLift
{
    static double soft(double u) { return u <= 0.0 ? 0.0 : u >= 1.0 ? 1.0 : u * u * (3.0 - 2.0 * u); }

    /** The beat of the build the k'th bar (0: at the DJ) comes on. One, two or three alone stay for two beats at most, so a long build counts late */
    static double comes(int whole, int k, int bars)
    {
        static const int quick[6] = { 0, 1, 2, 3, 4, 6 }, even[6] = { 0, 2, 4, 6, 7, 8 }, slow[6] = { 0, 2, 4, 6, 10, 14 };
        const int i = bars < 2 ? 0 : k * 5 / (bars - 1);
        const int at = i < 0 ? 0 : i > 5 ? 5 : i;
        return whole < 24 ? whole - 8 + quick[at] : whole < 44 ? whole - 16 + even[at] : whole - 22 + slow[at];
    }

    /** How much of its light the k'th bar has on beat `at` of `whole`. was: the row was lit before the build: it goes out softly, over a bar */
    static double bar(double at, int whole, int k, int bars, bool was)
    {
        const double from = comes(whole, 0, bars);
        if (at + 1e-6 < from)
            return was ? 1.0 - soft(at / 4.0) : 0.0;
        if (at + 1e-6 < comes(whole, k, bars))
            return 0.0;
        const double part = (at - from) / (whole - from);
        return TRACK_LIFT_WEAK + (TRACK_LIFT_FULL - TRACK_LIFT_WEAK) * (part > 1.0 ? 1.0 : part);
    }
};

#endif // TRACKLIFT_H
