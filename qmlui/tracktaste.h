/*
  Q Light Controller Plus - TRACK
  tracktaste.h

  The taste of what the engine draws itself (TRACK_APP_TASTE_R743; Tobias 12-30: "Taenker ogsaa thumps up/down kan bruges loebende til at vaegte alle
  de forskellige ting vi har bygget de sidste par dage").

  One small table: "<kind>/<name>" -> thumbs up, thumbs down.
    show     the heads' programmes (trackshows.h)            way      the laser bars' movements (trackbarways.h)
    bar      the laser bars' pictures (trackbars.h)          strobe   the strobe lamps' programmes (trackduet.h)
    build    climb, round, roundsoft, ball; count            break    breath: the strobe lamps breathe in a break
    lead     strobes, bars: who has a drop
  A thumb is shared by the ones that are lit when the finger lands; an aimed one counts three; NEXT a third of one down, and alone it never takes
  anything under 0.8. The weight goes softly towards 0.5 or 2 and is never past them: a thing is never voted out, and never forced in. Half of it is
  forgotten in 30 nights' use. No votes: 1, exactly.

  Only the sums are here; when, is tracktasteengine.h's. Plain C++, no Qt, no state.
*/

#ifndef TRACKTASTE_H
#define TRACKTASTE_H

#include <algorithm>
#include <cmath>

struct TrackTaste
{
    double up = 0.0, down = 0.0;

    static constexpr double Aimed = 3.0;         // a long press on the group
    static constexpr double Next = 1.0 / 3.0;    // NEXT, of a thumb down
    static constexpr double NextLeast = 0.8;     // ... which alone goes no further than this
    static constexpr double Slow = 4.0;          // so many thumbs that nobody has given: one alone moves it a little
    static constexpr double Most = 30.0;         // more than this is not remembered: a change of mind is heard
    static constexpr double Nights = 30.0;       // to the half
    static constexpr double Steps = 16.0;        // a whole-numbered draw is thrown in these

    /** 0.5 .. 2; strength 0 .. 2 is LIVE TUNING's (0: off) */
    double weight(double strength) const
    {
        if (up <= 0.0 && down <= 0.0)
            return 1.0;
        return std::exp2(std::clamp(strength * (up - down) / (up + down + Slow), -1.0, 1.0));
    }

    void vote(bool good, double much)
    {
        (good ? up : down) += much;
        const double all = up + down;
        if (all > Most)
        {
            up *= Most / all;
            down *= Most / all;
        }
    }

    void night()
    {
        const double keep = std::exp2(-1.0 / Nights);
        up *= keep;
        down *= keep;
    }

    bool gone() const { return up + down < 0.02; }

    /** One of two, `share` of the time the first: the odds times both weights' ratio (0.5 .. 2, so neither share more than doubles or halves), inside 3 .. 97 % */
    static double between(double share, double first, double second)
    {
        const double odds = std::clamp(first / second, 0.5, 2.0);
        if (odds == 1.0 || share < 0.03 || share > 0.97)
            return share;                // (his rule has one of them alone there)
        return std::clamp(share * odds / (share * odds + 1.0 - share), 0.03, 0.97);
    }
};

#endif
